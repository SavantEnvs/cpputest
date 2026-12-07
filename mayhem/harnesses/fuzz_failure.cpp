// Assertion failure messages through the public assertion macros (CHECK_EQUAL, STRCMP_EQUAL,
// STRNCMP_EQUAL, STRCMP_NOCASE_EQUAL, STRCMP_(NOCASE_)CONTAINS, MEMCMP_EQUAL, BITS_EQUAL,
// LONGS_EQUAL, DOUBLES_EQUAL, CHECK_COMPARE, CHECK_TEXT, FAIL ...), run inside a real test by
// upstream's TestTestingFixture. A failing assert builds a TestFailure subclass (TestFailure.cpp:
// SimpleString printable / padding / StringFromBinary* / difference position), reports it through
// TestResult -> TestOutput, and exits the test the way CppUTest always does. Byte 0 picks the
// assertion, the rest is split at the first '\n' into expected / actual.
// CHECK_EQUAL fails on !(e == a) and prints StringFrom() of both, which can be identical (e.g. two
// NaNs, or UtestShell::assertEquals as the macro expands): the path upstream fix dcc6640ea5
// (bound CheckEqualFailure difference scans) changed.
#include "CppUTest/TestHarness.h"
#include "CppUTest/TestTestingFixture.h"
#include "fuzz_quiet_io.h"
#include <stdint.h>
#include <string.h>
#include <string>

// The current input, set before and read-only during the one test run per input.
static unsigned g_sel;
static std::string g_a, g_b;

static void assertionBody()
{
    const char* ea = g_a.c_str();
    const char* eb = g_b.c_str();
    long la = 0, lb = 0;
    memcpy(&la, g_a.data(), g_a.size() < sizeof la ? g_a.size() : sizeof la);
    memcpy(&lb, g_b.data(), g_b.size() < sizeof lb ? g_b.size() : sizeof lb);
    double da = 0, db = 0;
    memcpy(&da, g_a.data(), g_a.size() < sizeof da ? g_a.size() : sizeof da);
    memcpy(&db, g_b.data(), g_b.size() < sizeof db ? g_b.size() : sizeof db);
    // MEMCMP_EQUAL reads `length` bytes of both buffers (its contract).
    size_t m = g_a.size() < g_b.size() ? g_a.size() : g_b.size();
    unsigned sel = g_sel;
    switch (sel % 17) {
    case 0: UtestShell::getCurrent()->assertEquals(true, ea, eb, eb, __FILE__, __LINE__); break;
    case 1: STRCMP_EQUAL_TEXT(ea, eb, "text"); break;
    case 2: STRNCMP_EQUAL(ea, eb, (size_t)(sel >> 4) * 4); break;
    case 3: STRCMP_NOCASE_EQUAL(ea, eb); break;
    case 4: STRCMP_CONTAINS(ea, eb); break;
    case 5: STRCMP_NOCASE_CONTAINS(ea, eb); break;
    case 6: MEMCMP_EQUAL_TEXT(g_a.data(), g_b.data(), m, ea); break;
    case 7: UtestShell::getCurrent()->assertBitsEqual((unsigned long)la, (unsigned long)lb, (unsigned long)(la ^ ~lb),
                1 + (sel >> 4) % sizeof(unsigned long), eb, __FILE__, __LINE__); break;
    case 8: LONGS_EQUAL_TEXT(la, lb, ea); break;
    case 9: UNSIGNED_LONGS_EQUAL((unsigned long)la, (unsigned long)lb); break;
    case 10: LONGLONGS_EQUAL(la, lb); break;
    case 11: DOUBLES_EQUAL(da, db, (double)(sel >> 4) / 8.0); break;
    case 12: CHECK_EQUAL(da, db); break;                                  // NaN == NaN is false
    case 13: CHECK_COMPARE_TEXT(la, <, lb, ea); break;
    case 14: CHECK_TEXT(la == lb, ea); break;
    case 15: UtestShell::getCurrent()->fail(ea, eb, (size_t)lb); break;   // FAIL at any location
    case 16: CHECK_EQUAL(SimpleString(ea), SimpleString(eb)); break;
    }
}

extern "C" int LLVMFuzzerInitialize(int*, char***) { fuzz_quiet_io(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* d, size_t n)
{
    if (n < 1) return -1;
    std::string s((const char*)d + 1, n - 1);
    size_t cut = s.find('\n');
    g_sel = d[0];
    g_a = s.substr(0, cut);
    g_b = cut == std::string::npos ? "" : s.substr(cut + 1);
    TestTestingFixture fixture;
    fixture.setOutputVerbose();
    fixture.setTestFunction(assertionBody);
    fixture.runAllTests();
    (void)fixture.getOutput().size();
    return 0;
}
