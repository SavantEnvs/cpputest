// MemoryLeakDetector: allocation bookkeeping (hash table, guard bytes, allocation stages, periods)
// and leak-report formatting, driven by an op sequence over a small slot table. Only valid API use:
// every free/realloc targets a live pointer the detector handed out, so a crash is the detector's.
// A private detector with a recording MemoryLeakFailure is built per input.
#include "CppUTest/TestHarness.h"
#include "CppUTest/MemoryLeakDetector.h"
#include "CppUTest/TestMemoryAllocator.h"
#include <fuzzer/FuzzedDataProvider.h>
#include <stdint.h>
#include <string.h>
#include <string>

class RecordingLeakFailure : public MemoryLeakFailure
{
public:
    size_t total = 0;
    virtual void fail(char* fail_string) CPPUTEST_OVERRIDE { total += strlen(fail_string); }
};

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* d, size_t n)
{
    FuzzedDataProvider fdp(d, n);
    RecordingLeakFailure failure;
    MemoryLeakDetector* det = new MemoryLeakDetector(&failure);
    TestMemoryAllocator* allocs[] = {defaultMallocAllocator(), defaultNewAllocator(), defaultNewArrayAllocator()};
    enum { SLOTS = 8 };
    char* mem[SLOTS] = {};
    int kind[SLOTS] = {};
    static const char* const files[] = {"a.cpp", "dir/b.c", "", "very/long/path/name/to/a/source/file.cpp"};
    det->enable();
    det->startChecking();
    for (int i = 0; i < 128 && fdp.remaining_bytes() > 0; i++) {
        int op = fdp.ConsumeIntegralInRange<int>(0, 8);
        int s = fdp.ConsumeIntegralInRange<int>(0, SLOTS - 1);
        const char* file = files[fdp.ConsumeIntegralInRange<int>(0, 3)];
        size_t line = fdp.ConsumeIntegral<uint16_t>();
        switch (op) {
        case 0: case 1:
            if (!mem[s]) {
                kind[s] = fdp.ConsumeIntegralInRange<int>(0, 2);
                mem[s] = det->allocMemory(allocs[kind[s]], fdp.ConsumeIntegralInRange<size_t>(0, 512), file, line, fdp.ConsumeBool());
            }
            break;
        case 2:
            if (mem[s]) { det->deallocMemory(allocs[kind[s]], mem[s], file, line); mem[s] = NULLPTR; }
            break;
        case 3:
            // reallocMemory is only defined for the malloc allocator.
            if (!mem[s] || kind[s] == 0) {
                kind[s] = 0;
                char* r = det->reallocMemory(allocs[0], mem[s], fdp.ConsumeIntegralInRange<size_t>(1, 512), file, line);
                if (r) mem[s] = r;
            }
            break;
        case 4: if (mem[s]) det->invalidateMemory(mem[s]); break;
        case 5:
            // End of a checking period, as MemoryLeakWarningPlugin does around each test:
            // stopChecking, report, then startChecking (which clears the report buffer).
            det->stopChecking();
            (void)strlen(det->report((MemLeakPeriod)fdp.ConsumeIntegralInRange<int>(0, 3)));
            det->startChecking();
            break;
        case 6: (void)det->totalMemoryLeaks((MemLeakPeriod)fdp.ConsumeIntegralInRange<int>(0, 3)); break;
        case 7: if (det->getCurrentAllocationStage() < 8) det->increaseAllocationStage(); break;
        case 8: det->markCheckingPeriodLeaksAsNonCheckingPeriod(); break;
        }
    }
    det->stopChecking();
    (void)strlen(det->report(mem_leak_period_all));
    for (int s = 0; s < SLOTS; s++)
        if (mem[s]) det->deallocMemory(allocs[kind[s]], mem[s], "end.cpp", 1);
    delete det;
    return 0;
}
