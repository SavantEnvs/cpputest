// CppUTestExt mocking: MockSupport expectations vs. actual calls with typed / string / memory-buffer
// / output parameters, return values, strict ordering, nested scopes, and the failure messages
// (MockFailure.cpp) that list expected and actual calls. The input is an op sequence. A recording
// MockFailureReporter (as upstream's own MockFailureReporterForTest) keeps failures in-process;
// a fresh MockSupport is built per input. MockNamedValue checks value types with test assertions
// (e.g. STRCMP_EQUAL in getStringValue), so the sequence runs inside a real test via upstream's
// TestTestingFixture, the way upstream's own mock tests run.
#include "CppUTest/TestHarness.h"
#include "CppUTestExt/MockSupport.h"
#include "CppUTestExt/MockFailure.h"
#include "CppUTest/TestTestingFixture.h"
#include "fuzz_quiet_io.h"
#include <fuzzer/FuzzedDataProvider.h>
#include <stdint.h>
#include <list>
#include <string>

class RecordingReporter : public MockFailureReporter
{
public:
    UtestShell shell;
    size_t total;
    RecordingReporter() : shell("MockGroup", "mockTest", "mock.cpp", 1), total(0) {}
    virtual void failTest(const MockFailure& failure) CPPUTEST_OVERRIDE { total += failure.getMessage().size(); }
    virtual UtestShell* getTestToFail() CPPUTEST_OVERRIDE { return &shell; }
};

static const char* const kNames[] = {"open", "read", "write", "close", "ioctl"};
static const char* const kParams[] = {"fd", "buf", "len", "flags", "out"};

// The current input, set before and read-only during the one test run per input.
static const uint8_t* g_data;
static size_t g_size;

static void mockBody()
{
    FuzzedDataProvider fdp(g_data, g_size);
    RecordingReporter reporter;
    MockSupport mock("fuzz");
    // What mock(name, reporter) does for the global instance (MockSupport.cpp mock()).
    mock.setActiveReporter(&reporter);
    mock.setDefaultComparatorsAndCopiersRepository();
    std::list<std::string> keep;        // string / buffer parameters are kept by pointer
    int outValue = 0;
    MockExpectedCall* exp = NULLPTR;
    MockActualCall* act = NULLPTR;
    for (int i = 0; i < 64 && fdp.remaining_bytes() > 0; i++) {
        int op = fdp.ConsumeIntegralInRange<int>(0, 17);
        const char* fname = kNames[fdp.ConsumeIntegralInRange<int>(0, 4)];
        const char* pname = kParams[fdp.ConsumeIntegralInRange<int>(0, 4)];
        switch (op) {
        case 0: exp = &mock.expectOneCall(fname); act = NULLPTR; break;
        case 1: exp = &mock.expectNCalls(fdp.ConsumeIntegralInRange<unsigned>(0, 4), fname); act = NULLPTR; break;
        case 2: mock.expectNoCall(fname); break;
        case 3: act = &mock.actualCall(fname); exp = NULLPTR; break;
        case 4: { int v = fdp.ConsumeIntegralInRange<int>(-2, 2);
                  if (exp) exp->withParameter(pname, v); if (act) act->withParameter(pname, v); break; }
        case 5: { const std::string& s = keep.emplace_back(fdp.ConsumeRandomLengthString(32));
                  if (exp) exp->withParameter(pname, s.c_str()); if (act) act->withParameter(pname, s.c_str()); break; }
        case 6: { const std::string& s = keep.emplace_back(fdp.ConsumeRandomLengthString(32));
                  if (exp) exp->withParameter(pname, (const unsigned char*)s.data(), s.size());
                  if (act) act->withParameter(pname, (const unsigned char*)s.data(), s.size()); break; }
        case 7: { double v = fdp.ConsumeFloatingPoint<double>();
                  if (exp) exp->withParameter(pname, v, 0.5); if (act) act->withParameter(pname, v); break; }
        case 8: { const std::string& s = keep.emplace_back(fdp.ConsumeBytesAsString(sizeof(int)));
                  if (exp && s.size() == sizeof(int)) exp->withOutputParameterReturning(pname, s.data(), s.size());
                  if (act) act->withOutputParameter(pname, &outValue); break; }
        case 9: if (exp) exp->andReturnValue(fdp.ConsumeIntegral<int>());
                if (act) (void)act->returnIntValueOrDefault(7); break;
        case 10: { const std::string& s = keep.emplace_back(fdp.ConsumeRandomLengthString(32));
                   if (exp) exp->andReturnValue(s.c_str()); if (act) (void)act->returnStringValueOrDefault("dflt"); break; }
        case 11: if (exp) exp->ignoreOtherParameters(); break;
        case 12: mock.strictOrder(); break;
        case 13: mock.ignoreOtherCalls(); break;
        case 14: { (void)mock.expectedCallsLeft(); if (mock.hasReturnValue()) (void)mock.returnValue().getType().size(); break; }
        case 15: mock.checkExpectations(); exp = NULLPTR; act = NULLPTR; break;
        case 16: { void* obj = (void*)(uintptr_t)(0x1000 + 0x10 * fdp.ConsumeIntegralInRange<int>(0, 3));
                   if (exp) exp->onObject(obj); if (act) act->onObject(obj); break; }
        case 17: { MockSupport& scope = *mock.getMockSupportScope(pname);
                   scope.setActiveReporter(&reporter);
                   act = NULLPTR; exp = &scope.expectOneCall(fname); break; }
        }
    }
    mock.checkExpectations();
    mock.clear();
}

extern "C" int LLVMFuzzerInitialize(int*, char***) { fuzz_quiet_io(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* d, size_t n)
{
    g_data = d;
    g_size = n;
    TestTestingFixture fixture;
    fixture.setTestFunction(mockBody);
    fixture.runAllTests();
    (void)fixture.getOutput().size();
    return 0;
}
