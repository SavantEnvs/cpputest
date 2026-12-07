// Shared by the harnesses: route CppUTest's platform I/O (console, JUnit files) to no-ops so a
// fuzz iteration writes nothing to stdout or the filesystem. This mocks the environment through
// CppUTest's own documented function-pointer hooks (PlatformSpecificFunctions_c.h); no project
// code is replaced.
#ifndef FUZZ_QUIET_IO_H
#define FUZZ_QUIET_IO_H
#include "CppUTest/PlatformSpecificFunctions.h"

static int fuzz_dummy_file;
static PlatformSpecificFile fuzzFOpen(const char*, const char*) { return &fuzz_dummy_file; }
static void fuzzFPuts(const char*, PlatformSpecificFile) {}
static void fuzzFClose(PlatformSpecificFile) {}
static void fuzzFlush(void) {}

static void fuzz_quiet_io(void)
{
    PlatformSpecificFOpen = fuzzFOpen;
    PlatformSpecificFPuts = fuzzFPuts;
    PlatformSpecificFClose = fuzzFClose;
    PlatformSpecificFlush = fuzzFlush;
}
#endif
