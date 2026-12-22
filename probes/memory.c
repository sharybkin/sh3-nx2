#include <switch.h>
#include <stdatomic.h>
#include "../src/runtime/host.h"
#include "../src/runtime/rt.h"
#include "../src/runtime/nx2.h"

static _Thread_local int identity;
static atomic_int ready, gate, self_wait, active, done;
static atomic_uint progress[2];

static void wait_for(atomic_int *flag, int n) {
    u64 start = armGetSystemTick();
    while (atomic_load(flag) != n) {
        if (armTicksToNs(armGetSystemTick() - start) > 5000000000ull)
            rt_fatal("timeout waiting for stage %d, observed %d", n, atomic_load(flag));
        svcSleepThread(1000000);
    }
}

static void worker(void *arg) {
    int index = (int)(uintptr_t)arg;
    identity = index + 1;
    atomic_fetch_add(&ready, 1);
    wait_for(&gate, 1);
    if (!index) {
        host_thread_pause(host_thread_self());  /* consumes the early wake */
        atomic_store(&self_wait, 1);
        host_thread_pause(host_thread_self());
    }
    atomic_fetch_add(&active, 1);
    while (!atomic_load(&done)) {
        if (identity != index + 1) rt_fatal("TLS mismatch");
        atomic_fetch_add(&progress[index], 1);
        svcSleepThread(1000000);
    }
    if (index) host_thread_exit();
}

static void wait_progress(unsigned i) {
    u64 start = armGetSystemTick();
    unsigned previous = atomic_load(&progress[i]);
    while (atomic_load(&progress[i]) - previous < 5) {
        if (armTicksToNs(armGetSystemTick() - start) > 5000000000ull)
            rt_fatal("worker %u stalled", i);
        svcSleepThread(1000000);
    }
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    probe_start("sdmc:/switch/sh3-memory.log");
    nx2_init();
    nx2_page_test();
    uint8_t *base = host_arena_reserve();
    rt_log("window ready, checking distant pages");
    const uint32_t pages[] = {0x400000, 0x0ec00000, 0x10000000, 0xeffff000};
    for (unsigned i = 0; i < 4; i++) {
        host_arena_commit(pages[i], 4096);
        if (base[pages[i]] || base[pages[i]+4095]) rt_fatal("nonzero page");
        base[pages[i]] = i + 1;
        base[pages[i]+4095] = i + 5;
        host_arena_commit(pages[i]+1, 200);
    }
    for (unsigned i = 0; i < 4; i++)
        if (base[pages[i]] != i+1 || base[pages[i]+4095] != i+5) rt_fatal("alias or lost data");
    nx2_check_guards();
    rt_log("two threads, synthetic start gate and early resume");
    HostThread *a = host_thread_start(worker, NULL, 16u << 20);
    HostThread *b = host_thread_start(worker, (void *)1, 8u << 20);
    wait_for(&ready, 2);
    if (host_workers() != 2) rt_fatal("worker registration");
    if (active || self_wait || identity) rt_fatal("start gate or TLS isolation");
    host_thread_resume(a);
    atomic_store(&gate, 1);
    wait_for(&self_wait, 1);
    wait_progress(1);
    if (progress[0]) rt_fatal("self pause ignored");
    host_thread_resume(a);
    wait_for(&active, 2);
    wait_progress(0);
    rt_log("external pause and resume");
    host_thread_pause(b);
    unsigned stopped = progress[1];
    wait_progress(0);
    if (progress[1] != stopped) rt_fatal("external pause ignored");
    host_thread_resume(b);
    wait_progress(1);
    host_use_single_core(0);
    atomic_store(&done, 1);
    host_thread_join(a, 5000000000ull);
    host_join_others();
    if (host_workers()) rt_fatal("workers remain after kernel joins");
    nx2_release();
    rt_log("PASS memory and threads");
    return 0;
}
