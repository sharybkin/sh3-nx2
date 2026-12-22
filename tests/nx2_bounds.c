#include <assert.h>
#include "../src/runtime/guest_bounds.h"

int main(void) {
    uint32_t lo = 1, hi = 2;
    assert(!guest_pages(0, 1, &lo, &hi));
    assert(!guest_pages(0x400000, 0, &lo, &hi));
    assert(!guest_pages(0xefffffff, 2, &lo, &hi));
    assert(!guest_pages(0xfe000000, 4, &lo, &hi));
    assert(!guest_pages(0x400000, UINT32_MAX, &lo, &hi));
    assert(lo == 1 && hi == 2);
    assert(guest_pages(0xefffffff, 1, &lo, &hi));
    assert(lo == 0xeffff000 && hi == HEAP_HI);
    assert(guest_pages(0x400000, 0x6d7c0a8, &lo, &hi) && hi == 0x717d000);
    assert(guest_span(99, 1, 100) && !guest_span(99, 2, 100));
    assert(guest_span(100, 0, 100) && !guest_span(UINT32_MAX, UINT32_MAX, 100));
    assert(guest_span(0x1000, 0x3000, 0x4000) && !guest_span(0x1000, SIZE_MAX, 0x4000));
    const uint8_t string[] = { 'a', 0, 'b', 0, 0, 0 };
    assert(guest_string_bytes(string, 2, 1) == 2);
    assert(!guest_string_bytes(string, 1, 1));
    assert(guest_string_bytes(string, 6, 2) == 6);
    assert(!guest_string_bytes(string, 5, 2));
    assert(!guest_string_bytes(string, 1, 2));
    assert(!guest_span(HEAP_HI - 4, (uint64_t)UINT32_MAX * 2, HEAP_HI));
    assert(guest_class(0, 16) == 5 && guest_class(16, 16) == 5);
    assert(guest_class(17, 16) == 6 && guest_class(UINT32_MAX, 16) == 0);
    uint32_t top = HEAP_HI - 32, commit = HEAP_HI;
    assert(!guest_grow(6, &top, &commit));
    assert(top == HEAP_HI - 32 && commit == HEAP_HI);
    assert(guest_grow(5, &top, &commit) && top == HEAP_HI && commit == HEAP_HI);
    assert(!guest_grow(5, &top, &commit) && top == HEAP_HI);
    assert(guest_rep(0x10004, 2, 4, 1, &lo, &hi) && lo == 0x10000 && hi == 0x10008);
    assert(!guest_rep(0x10003, 2, 4, 1, &lo, &hi));
    assert(!guest_rep(0x400000, 0x40000000, 4, 0, &lo, &hi));
    assert(guest_rep(HEAP_HI - 4, 1, 4, 0, &lo, &hi));
    assert(!guest_rep(HEAP_HI - 3, 1, 4, 0, &lo, &hi));
    assert(guest_core(0, 0) < 0 && guest_core(1ull << 40, 0) < 0);
    assert(guest_core(0x2a, 0) == 1 && guest_core(0x2a, 4) == 3);
    assert(!guest_gl(4, 2, 1, 1) && !guest_gl(4, 3, 0, 1));
    assert(!guest_gl(4, 6, 1, 0) && guest_gl(4, 5, 0, 1) && guest_gl(4, 3, 1, 1));
}
