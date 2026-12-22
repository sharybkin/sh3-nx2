#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define GUEST_LOW_GUARD 0x10000u
#define HEAP_LO 0x10000000u
#define HEAP_HI 0xf0000000u
#define HEAP_COMMIT_STEP (8u << 20)

static inline bool guest_span(size_t start, size_t bytes, size_t end) {
    return start <= end && bytes <= end - start;
}

static inline size_t guest_string_bytes(const uint8_t *data, size_t room, unsigned width) {
    if (width == 1) {
        const uint8_t *end = memchr(data, 0, room);
        return end ? (size_t)(end - data) + 1 : 0;
    }
    for (size_t i = 0; i + 1 < room; i += 2)
        if (!data[i] && !data[i + 1]) return i + 2;
    return 0;
}

static inline bool guest_pages(uint32_t va, uint32_t len, uint32_t *lo, uint32_t *hi) {
    if (!len || va < GUEST_LOW_GUARD || !guest_span(va, len, HEAP_HI)) return false;
    *lo = va & ~0xfffu;
    *hi = (va + len + 0xfffu) & ~0xfffu;
    return true;
}

static inline bool guest_rep(uint32_t va, uint32_t count, unsigned width, int backward,
                             uint32_t *lo, uint32_t *hi) {
    uint64_t n = (uint64_t)count * width;
    uint64_t start = backward ? (uint64_t)va + width - n : va;
    if (!n || start < GUEST_LOW_GUARD || !guest_span(start, n, HEAP_HI)) return false;
    *lo = start;
    *hi = start + n;
    return true;
}

static inline unsigned guest_class(uint32_t request, unsigned header) {
    unsigned cls = 5;
    while ((1ull << cls) < (uint64_t)request + header) cls++;
    return (1ull << cls) <= HEAP_HI - HEAP_LO ? cls : 0;
}

static inline bool guest_grow(unsigned cls, uint32_t *top, uint32_t *commit) {
    if (cls < 5 || cls >= 32 || !guest_span(*top, 1u << cls, HEAP_HI)) return false;
    uint64_t end = (uint64_t)*top + (1u << cls);
    uint64_t aligned = (end + HEAP_COMMIT_STEP - 1) & ~(uint64_t)(HEAP_COMMIT_STEP - 1);
    if (aligned > HEAP_HI) return false;
    *top = end;
    *commit = aligned;
    return true;
}

static inline int guest_core(uint64_t mask, unsigned index) {
    unsigned available = (uint32_t)mask;
    if (!available) return -1;
    index %= __builtin_popcount(available);
    while (index--) available &= available - 1;
    return __builtin_ctz(available);
}

static inline bool guest_gl(int major, int minor, bool extension, bool core) {
    return core && (major > 4 || (major == 4 && (minor >= 5 || (minor >= 3 && extension))));
}
