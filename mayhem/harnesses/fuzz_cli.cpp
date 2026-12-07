// Test-runner command line: CommandLineTestRunner(argc, argv, registry).runAllTestsMain() ->
// CommandLineArguments::parse (every flag), TestFilter matching, registry shuffle/reverse/listing
// and the console / JUnit / TeamCity outputs. The input is split on '\n' or NUL into argv.
// A fresh TestRegistry holding a fixed set of tests is built per input, so -s/-b reordering and
// plugin state never leak into the next input. File/console output goes to no-op hooks.
#include "CppUTest/TestHarness.h"
#include "CppUTest/CommandLineTestRunner.h"
#include "CppUTest/TestRegistry.h"
#include "CppUTest/TestTestingFixture.h"
#include "fuzz_quiet_io.h"
#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>

static void failingBody() { CHECK_EQUAL(1, 2); }
static void stringBody() { STRCMP_EQUAL("expected", "actual"); }

extern "C" int LLVMFuzzerInitialize(int*, char***) { fuzz_quiet_io(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* d, size_t n)
{
    std::vector<std::string> args;
    args.push_back("fuzz_cli");
    std::string cur;
    for (size_t i = 0; i < n && args.size() < 32; i++) {
        if (d[i] == '\n' || d[i] == '\0') { args.push_back(cur); cur.clear(); }
        else cur += (char)d[i];
    }
    if (args.size() < 32 && !cur.empty()) args.push_back(cur);
    for (size_t i = 1; i < args.size(); i++) {
        const std::string& a = args[i];
        // Documented runner behaviours, not input handling: "-p" forks a process per test, "-f"
        // deliberately crashes on the first failure, "-r<N>" repeats the whole run N times.
        if (a == "-p" || a == "-f" || a.compare(0, 2, "-r") == 0) return -1;
    }
    std::vector<const char*> av;
    for (size_t i = 0; i < args.size(); i++) av.push_back(args[i].c_str());

    TestRegistry registry;
    UtestShell a1("Alpha", "first", "alpha.cpp", 10);
    UtestShell a2("Alpha", "second", "alpha.cpp", 20);
    UtestShell b1("Beta.Group", "with spaces & <xml>", "beta/dir.cpp", 30);
    IgnoredUtestShell ig("Beta.Group", "ignored", "beta/dir.cpp", 40);
    ExecFunctionTestShell f1;
    f1.setGroupName("Gamma"); f1.setTestName("fails"); f1.setFileName("gamma.cpp");
    ExecFunctionWithoutParameters fail1(failingBody);
    f1.testFunction_ = &fail1;
    ExecFunctionTestShell f2;
    f2.setGroupName("Gamma"); f2.setTestName("strcmp"); f2.setFileName("gamma.cpp");
    ExecFunctionWithoutParameters fail2(stringBody);
    f2.testFunction_ = &fail2;
    registry.addTest(&a1); registry.addTest(&a2); registry.addTest(&b1);
    registry.addTest(&ig); registry.addTest(&f1); registry.addTest(&f2);

    TestRegistry* saved = TestRegistry::getCurrentRegistry();
    {
        CommandLineTestRunner runner((int)av.size(), av.data(), &registry);
        (void)runner.runAllTestsMain();
    }
    TestRegistry::getCurrentRegistry()->setCurrentRegistry(saved);
    f1.testFunction_ = NULLPTR; f2.testFunction_ = NULLPTR;
    return 0;
}
