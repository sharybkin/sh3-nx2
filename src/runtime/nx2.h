#pragma once
#if !defined(__SWITCH__) || !defined(__SWITCH2__)
#error "Use the libounce Switch2.cmake toolchain"
#endif
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

void nx2_init(void);
int nx2_next_core(void);
void nx2_pin(int core);
void nx2_heap(const char *stage);
void nx2_result(unsigned rc, const char *what);
bool nx2_committed(uint32_t va, size_t n);
void *nx2_buffer(uint32_t va, size_t n);
size_t nx2_string_bytes(uint32_t va, unsigned width);
void nx2_gl_attributes(void);
struct SDL_Window;
void *nx2_gl_open(struct SDL_Window *w);
void nx2_gl_check(const char *stage);
void nx2_release(void);

#ifdef SH3_PROBE
void probe_start(const char *path);
void nx2_page_test(void);
void nx2_check_guards(void);
#endif
