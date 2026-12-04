#include "check.hpp"

#include <iostream>

void test_skeleton() { CHECK(true); }

int main() {
    void (*tests[])() = {test_skeleton};

    int failed = 0;
    for (void (*test)() : tests) {
        try {
            test();
        } catch (const CheckFailure &failure) {
            std::cerr << failure.what() << '\n';
            ++failed;
        }
    }

    if (failed == 0) {
        std::cout << "all checks passed\n";
        return 0;
    }
    std::cout << failed << " checks failed\n";
    return 1;
}
