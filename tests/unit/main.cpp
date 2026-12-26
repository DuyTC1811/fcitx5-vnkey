// Chay moi TEST da dang ky.  ./test_engine [chuoi-loc]  -> chi chay test co "Suite.Name" chua chuoi loc.
#include <cstdio>
#include <exception>
#include <string>

#include "framework.h"

int main(const int argc, char** argv) {
    const std::string filter = argc > 1 ? argv[1] : "";
    int ran = 0;
    int failedTests = 0;

    for (const auto& [suite, name, fn]: test::registry()) {
        const std::string fullName = std::string(suite) + "." + name;
        if (!filter.empty() && fullName.find(filter) == std::string::npos) {
            continue;
        }
        ++ran;
        const int failuresBefore = test::state().failedChecks;
        try {
            fn();
        } catch (const std::exception& e) {
            test::fail(__FILE__, __LINE__, std::string("exception: ") + e.what());
        }
        const bool ok = test::state().failedChecks == failuresBefore;
        if (!ok) {
            ++failedTests;
        }
        std::printf("[%s] %s\n", ok ? " OK " : "FAIL", fullName.c_str());
    }

    std::printf("\n%d test, %d kiem tra, %d test loi\n", ran, test::state().checks, failedTests);
    if (ran == 0) {
        std::printf("Khong co test nao khop bo loc \"%s\"\n", filter.c_str());
        return 1;
    }
    return failedTests == 0 ? 0 : 1;
}
