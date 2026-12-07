// Result reporters: JUnitTestOutput (XML/file-name encoding, package name), TeamCityTestOutput
// (escaping) and ConsoleTestOutput driven through TestResult with input-chosen group / test /
// file names and failure messages. File and console writes go to no-op hooks.
#include "CppUTest/TestHarness.h"
#include "CppUTest/JUnitTestOutput.h"
#include "CppUTest/TeamCityTestOutput.h"
#include "CppUTest/TestOutput.h"
#include "CppUTest/TestResult.h"
#include "CppUTest/TestFailure.h"
#include "fuzz_quiet_io.h"
#include <fuzzer/FuzzedDataProvider.h>
#include <stdint.h>
#include <list>
#include <string>

extern "C" int LLVMFuzzerInitialize(int*, char***) { fuzz_quiet_io(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* d, size_t n)
{
    FuzzedDataProvider fdp(d, n);
    int kind = fdp.ConsumeIntegralInRange<int>(0, 2);
    bool verbose = fdp.ConsumeBool();
    std::string pkg = fdp.ConsumeRandomLengthString(64);
    std::string group = fdp.ConsumeRandomLengthString(64);
    TestOutput* out;
    if (kind == 0) { JUnitTestOutput* j = new JUnitTestOutput(); if (!pkg.empty()) j->setPackageName(pkg.c_str()); out = j; }
    else if (kind == 1) out = new TeamCityTestOutput();
    else out = new ConsoleTestOutput();
    if (verbose) out->verbose(TestOutput::level_veryVerbose);
    out->color();
    TestResult result(*out);
    result.testsStarted();
    std::list<std::string> keep;
    int groups = 0;
    while (fdp.remaining_bytes() > 0 && groups++ < 4) {
        int tests = fdp.ConsumeIntegralInRange<int>(1, 4);
        UtestShell* first = NULLPTR;
        for (int t = 0; t < tests && fdp.remaining_bytes() > 0; t++) {
            // UtestShell keeps the name/file pointers, so they must outlive the shell.
            const std::string& name = keep.emplace_back(fdp.ConsumeRandomLengthString(64));
            const std::string& file = keep.emplace_back(fdp.ConsumeRandomLengthString(64));
            std::string msg = fdp.ConsumeRandomLengthString(256);
            size_t line = fdp.ConsumeIntegral<uint16_t>();
            UtestShell* shell = new UtestShell(group.c_str(), name.c_str(), file.c_str(), line);
            if (!first) { first = shell; result.currentGroupStarted(shell); }
            result.currentTestStarted(shell);
            result.countTest();
            result.countRun();
            if (fdp.ConsumeBool()) {
                TestFailure failure(shell, file.c_str(), line, msg.c_str());
                result.addFailure(failure);
            } else {
                result.print(msg.c_str());
            }
            result.currentTestEnded(shell);
            if (shell != first) delete shell;
        }
        if (first) { result.currentGroupEnded(first); delete first; }
        group = fdp.ConsumeRandomLengthString(64);
    }
    result.testsEnded();
    delete out;
    return 0;
}
