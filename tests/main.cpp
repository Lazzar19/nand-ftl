#include "check.hpp"

#include <iostream>

void test_geometry_rejects_op_that_does_not_divide();
void test_locked_geometries();
void test_fresh_nand();
void test_program_order_counters_and_timing();
void test_double_program();
void test_program_hole();
void test_program_out_of_range();
void test_factory_program_skips_erase();
void test_invalidate();
void test_read();
void test_erase_refuses_valid_page();
void test_erase_resets_block();
void test_free_pool();
void test_retirement();
void test_erase_range_includes_zero_and_retired();

int main() {
    void (*tests[])() = {
        test_geometry_rejects_op_that_does_not_divide,
        test_locked_geometries,
        test_fresh_nand,
        test_program_order_counters_and_timing,
        test_double_program,
        test_program_hole,
        test_program_out_of_range,
        test_factory_program_skips_erase,
        test_invalidate,
        test_read,
        test_erase_refuses_valid_page,
        test_erase_resets_block,
        test_free_pool,
        test_retirement,
        test_erase_range_includes_zero_and_retired,
    };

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
