#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <switch.h>
#include "../src/runtime/nx2.h"

static FILE *logfile;

void probe_start(const char *path) {
    logfile = fopen(path, "w");
    if (!logfile) exit(1);
    fprintf(logfile, "START %s\n", path);
    if (fflush(logfile)) exit(1);
}

void rt_log(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(logfile, fmt, ap);
    va_end(ap);
    fputc('\n', logfile);
    if (fflush(logfile)) svcExitProcess();
}

_Noreturn void rt_fatal(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(logfile, "FAIL ");
    vfprintf(logfile, fmt, ap);
    va_end(ap);
    fputc('\n', logfile);
    fclose(logfile);
    svcExitProcess();
}
