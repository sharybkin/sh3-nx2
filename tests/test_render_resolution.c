#include "../src/runtime/rt.h"
#include <assert.h>

static uint32_t guest_memory[0x730000 / sizeof(uint32_t)];
ptrdiff_t g_xbox_mem_offset;
RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_esp, g_ebx, g_esi, g_edi;
RECOMP_TLS uint32_t g_ebp, g_seh_ebp;
RECOMP_TLS double g_fp_stack[8];
RECOMP_TLS int g_fp_top, g_fp_cmp, g_df;
RECOMP_TLS uint16_t g_fp_control_word, g_fp_cc;

static unsigned writes;
static int fail_apply;
static int rollback;

void sub_00402E00(void);

void sub_00402E00_gen(void) {
    if (!fail_apply && !rollback) {
        MEM32(0x72BFD0) = ARG(0);
        MEM32(0x72BFD4) = ARG(1);
    }
    g_eax = fail_apply;
    g_ecx = 23;
    g_edx = 42;
    g_esp += 4;
}

uint32_t guest_call(uint32_t va, int nargs, const uint32_t *args, int stdcall) {
    assert(va == 0x5F0A80u && !nargs && !args && !stdcall);
    assert(MEM32(0x72BFD0) == 1024 && MEM32(0x72BFD4) == 1024);
    ++writes;
    g_eax = g_ecx = g_edx = 0;
    g_fp_stack[0] = 4.0;
    g_fp_top = g_fp_cmp = g_df = 0;
    g_fp_control_word = g_fp_cc = 0;
    return 0;
}

static void apply(uint32_t from, uint32_t size, int fail, int roll_back) {
    g_esp = 0x1000;
    MEM32(g_esp) = from;
    ARG(0) = ARG(1) = size;
    fail_apply = fail;
    rollback = roll_back;
    g_fp_stack[0] = 3.0;
    g_fp_top = g_fp_cmp = g_df = 1;
    g_fp_control_word = 0x37f;
    g_fp_cc = 0x4000;
    sub_00402E00();
    assert(g_esp == 0x1004 && g_eax == (uint32_t)fail && g_ecx == 23 && g_edx == 42);
    assert(g_fp_stack[0] == 3.0 && g_fp_top == 1 && g_fp_cmp == 1 && g_df == 1);
    assert(g_fp_control_word == 0x37f && g_fp_cc == 0x4000);
}

int main(void) {
    g_xbox_mem_offset = (ptrdiff_t)guest_memory;
    MEM32(0x72BFD0) = MEM32(0x72BFD4) = 512;
    apply(0x5E5DA7u, 1024, 1, 0);
    apply(0x5E5DA7u, 1024, 0, 1);
    apply(0x1234u, 1024, 0, 0);
    apply(0x5E5DA7u, 1024, 0, 0);
    assert(writes == 0);
    MEM32(0x72BFD0) = MEM32(0x72BFD4) = 512;
    apply(0x5E5DA7u, 1024, 0, 0);
    assert(writes == 1);
    apply(0x5E5DA7u, 1024, 0, 0);
    assert(writes == 1);
    return 0;
}
