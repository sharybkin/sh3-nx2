#include <switch.h>
#include <switch2/memory/heap.h>
#include <malloc.h>
#include <stdatomic.h>
#include "../runtime/host.h"
#include "../runtime/rt.h"
#include "../runtime/nx2.h"
#include "../runtime/guest_bounds.h"

#define PAGE 4096u
#define WINDOW (1ull << 32)
#define RESERVE (512ull << 20)
#define SPAN (WINDOW + 2 * PAGE)

static uint32_t cores;
static atomic_uint next_core;
static atomic_int pinned = -1;
static uint8_t *base;
static VirtmemReservation *reservation;
static atomic_size_t committed;
static atomic_ullong least_free = UINT64_MAX;
static Mutex map_lock;
static struct { uint32_t va, len; void *src; } mappings[512];
static unsigned count;
/* Publish each [lo, hi) as one word. Adjacent heap commits share a span. */
static atomic_ullong spans[8];

void nx2_result(unsigned rc, const char *what) {
    if (R_FAILED(rc)) rt_fatal("%s: %08x", what, rc);
}

static u64 info(InfoType type) {
    u64 value;
    nx2_result(svcGetInfo(&value, type, CUR_PROCESS_HANDLE, 0), "svcGetInfo");
    return value;
}

void nx2_heap(const char *stage) {
    unsigned long long bytes = heapGetFreeSize(), old = atomic_load(&least_free);
    while (old > bytes && !atomic_compare_exchange_weak(&least_free, &old, bytes)) {}
    rt_log("%s heap total=%llu free=%llu min=%llu guest committed=%zu reserve=%llu",
           stage, (unsigned long long)heapGetTotalSize(), bytes, atomic_load(&least_free),
           atomic_load(&committed), RESERVE);
}

void nx2_init(void) {
    static const unsigned svcs[] = {2,4,5,6,8,9,0x0f,0x29,0x32,0x73,0x74,0x77};
    for (unsigned i = 0; i < sizeof svcs / sizeof *svcs; i++)
        rt_log("SVC %02x hinted=%d", svcs[i], envIsSyscallHinted(svcs[i]));
    u64 mask = info(InfoType_CoreMask), priorities = info(InfoType_PriorityMask);
    rt_log("core mask=%llx priority mask=%llx", (unsigned long long)mask, (unsigned long long)priorities);
    cores = (uint32_t)mask;
    if (!cores || !(priorities & (1ull << 0x3b))) rt_fatal("missing usable core or guest priority 0x3b");
    nx2_heap("init");
}

int nx2_next_core(void) {
    int core = atomic_load(&pinned);
    if (core < 0) core = guest_core(cores, atomic_fetch_add(&next_core, 1));
    if (core < 0) rt_fatal("no allowed core");
    return core;
}

void nx2_pin(int core) {
    if (core >= 0) {
        core = guest_core(cores, core);
        if (core < 0) rt_fatal("no allowed core for affinity");
        nx2_result(svcSetThreadCoreMask(CUR_THREAD_HANDLE, core, 1u << core), "affinity");
    }
    atomic_store(&pinned, core);
}

static void permission(void *p, size_t n, unsigned expected) {
    for (uintptr_t at = (uintptr_t)p, end = at + n; at < end;) {
        MemoryInfo region;
        u32 page;
        nx2_result(svcQueryMemory(&region, &page, at), "query permissions");
        if (region.perm != expected || region.addr + region.size <= at)
            rt_fatal("permission at %p: %x expected %x", (void *)at, region.perm, expected);
        at = region.addr + region.size;
    }
}

static void protect(void *p, size_t n, unsigned perm) {
    nx2_result(svcSetMemoryPermission(p, n, perm), "protect");
    permission(p, n, perm);
}

void *host_arena_reserve(void) {
    u64 stack = info(InfoType_StackRegionSize);
    rt_log("stack region=%llu", (unsigned long long)stack);
    uint8_t *area = NULL;
    if (stack >= SPAN + RESERVE && envIsSyscallHinted(4) && envIsSyscallHinted(5)) {
        virtmemLock();
        area = virtmemFindStack(SPAN, PAGE);
        if (area) reservation = virtmemAddReservation(area, SPAN);
        virtmemUnlock();
    }
    if (reservation) {
        rt_log("sparse stack window");
        permission(area, SPAN, Perm_None);
    } else {
        rt_log("protected heap window");
        if (!envIsSyscallHinted(2) || heapGetFreeSize() < SPAN + RESERVE)
            rt_fatal("cannot safely reserve 4 GiB with headroom");
        area = memalign(PAGE, SPAN);
        if (!area || heapGetFreeSize() < RESERVE) rt_fatal("4 GiB allocation or headroom failed");
        protect(area, SPAN, Perm_None);
    }
    base = area + PAGE;
    nx2_heap("reserved");
    return base;
}

static uint32_t span_end(uint32_t va) {
    for (unsigned i = 0; i < sizeof spans / sizeof *spans; i++) {
        uint64_t span = atomic_load(&spans[i]);
        if (!span) break;
        if (va >= span >> 32 && va < (uint32_t)span) return (uint32_t)span;
    }
    return 0;
}

bool nx2_committed(uint32_t va, size_t n) {
    return !n || guest_span(va, n, span_end(va));
}

void *nx2_buffer(uint32_t va, size_t n) {
    if (!nx2_committed(va, n)) rt_fatal("guest buffer %08x+%zu outside mapped memory", va, n);
    return va ? base + va : NULL;
}

size_t nx2_string_bytes(uint32_t va, unsigned width) {
    uint32_t end = span_end(va);
    size_t bytes = end ? guest_string_bytes(base + va, end - va, width) : 0;
    if (!bytes) rt_fatal("unterminated guest string %08x width %u", va, width);
    return bytes;
}

void recomp_check_rep(uint32_t va, uint32_t length, unsigned width, int backward) {
    if (!length) return;
    uint32_t lo, hi;
    if (!guest_rep(va, length, width, backward, &lo, &hi) || !nx2_committed(lo, hi-lo))
        rt_fatal("guest REP %08x count %u width %u DF %d", va, length, width, backward);
}

void host_arena_commit(uint32_t va, uint32_t len) {
    if (!len) return;
    uint32_t lo, hi;
    if (!base || !guest_pages(va, len, &lo, &hi)) rt_fatal("invalid commit %08x+%x", va, len);
    mutexLock(&map_lock);
    if (nx2_committed(lo, hi-lo)) { mutexUnlock(&map_lock); return; }
    unsigned slot = 0;
    uint32_t start = lo;
    for (unsigned i = 0; i < sizeof spans / sizeof *spans; i++) {
        uint64_t span = atomic_load(&spans[i]);
        if (!span) break;
        if (lo < (uint32_t)span && hi > (span >> 32)) rt_fatal("overlapping commit %08x", va);
        if (lo == (uint32_t)span) { slot = i; start = span >> 32; }
        else if (start == lo) slot = i + 1;
    }
    if (slot >= sizeof spans / sizeof *spans || count >= sizeof mappings / sizeof *mappings)
        rt_fatal("too many guest regions");
    size_t n = hi - lo;
    void *src = NULL;
    if (reservation) {
        if (heapGetFreeSize() < n + RESERVE) rt_fatal("guest commit exceeds heap budget");
        src = memalign(PAGE, n);
        if (!src || heapGetFreeSize() < RESERVE) rt_fatal("guest backing allocation failed");
        Result rc = svcMapMemory(base + lo, src, n);
        if (R_FAILED(rc)) { free(src); rt_fatal("map %08x+%zx: %x", lo, n, rc); }
        permission(src, n, Perm_None);
        permission(base + lo, n, Perm_Rw);
    } else protect(base + lo, n, Perm_Rw);
    memset(base + lo, 0, n);
    mappings[count++] = (typeof(*mappings)){lo, n, src};
    atomic_fetch_add(&committed, n);
    atomic_store(&spans[slot], ((uint64_t)start << 32) | hi);
    mutexUnlock(&map_lock);
    nx2_heap("commit");
}

#ifdef SH3_PROBE
void nx2_page_test(void) {
    rt_log("isolated page protection");
    if (!envIsSyscallHinted(2)) rt_fatal("no page permission hint");
    uint8_t *page = memalign(PAGE, PAGE);
    if (!page) rt_fatal("page allocation");
    page[0] = 123;
    protect(page, PAGE, Perm_None);
    protect(page, PAGE, Perm_Rw);
    if (page[0] != 123) rt_fatal("page lost data");
    free(page);
}

void nx2_check_guards(void) {
    permission(base - PAGE, PAGE * 2, Perm_None);
    permission(base + 0x8000000, PAGE, Perm_None);
    permission(base + 0xfe000000, PAGE, Perm_None);
    permission(base + WINDOW - PAGE, PAGE * 2, Perm_None);
    if (nx2_committed(0x400fff, 2) || !nx2_committed(0x400fff, 1)) rt_fatal("span check");
}

#endif

void nx2_release(void) {
    rt_log("release window");
    if (reservation) {
        while (count) {
            typeof(*mappings) m = mappings[--count];
            nx2_result(svcUnmapMemory(base + m.va, m.src, m.len), "unmap");
            permission(m.src, m.len, Perm_Rw);
            permission(base + m.va, m.len, Perm_None);
            free(m.src);
        }
        virtmemLock();
        virtmemRemoveReservation(reservation);
        virtmemUnlock();
    } else {
        protect(base - PAGE, SPAN, Perm_Rw);
        free(base - PAGE);
    }
    atomic_store(&committed, 0);
    nx2_heap("released");
}
