#include "check.hpp"
#include "ftl/report.hpp"

#include <iostream>

void test_report_header_matches() {
    CHECK(report_header() ==
          "policy    workload   accepted  rejected  programs  erases  waf    min  max  dead  time");
}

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
void test_unwritten_read_is_empty();
void test_out_of_range_lba_throws();
void test_none_appends_on_lowest_free_block();
void test_overwrite_invalidates_old_page();
void test_rejected_write_leaves_the_map();
void test_sequential_fill_invariant_9();
void test_sequential_two_passes_reclaim();
void test_greedy_victim_is_the_block_with_more_invalid_pages();
void test_short_life_retires_and_rejects();
void test_dynamic_and_static_invariant_9();
void test_dynamic_and_static_invariant_10();
void test_comparison_runs_finish();
void test_hot_cold_wear_and_static_cost();
void test_tight_random_amplification_exceeds_demo();
void test_hotcold_invariant_9();
void test_hotcold_amplification_is_lower();
void test_fifth_write_uses_a_different_block_from_a_fresh_lba();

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
        test_unwritten_read_is_empty,
        test_out_of_range_lba_throws,
        test_none_appends_on_lowest_free_block,
        test_overwrite_invalidates_old_page,
        test_rejected_write_leaves_the_map,
        test_sequential_fill_invariant_9,
        test_sequential_two_passes_reclaim,
        test_greedy_victim_is_the_block_with_more_invalid_pages,
        test_short_life_retires_and_rejects,
        test_dynamic_and_static_invariant_9,
        test_dynamic_and_static_invariant_10,
        test_comparison_runs_finish,
        test_hot_cold_wear_and_static_cost,
        test_tight_random_amplification_exceeds_demo,
        test_hotcold_invariant_9,
        test_hotcold_amplification_is_lower,
        test_fifth_write_uses_a_different_block_from_a_fresh_lba,
        test_report_header_matches,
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
