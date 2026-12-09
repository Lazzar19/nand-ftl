#include "check.hpp"
#include "ftl/nand.hpp"

#include <stdexcept>
#include <utility>

namespace {

Geometry sample() { return Geometry(4, 4, 3, 1, 4); }

template <typename F> void expect_logic_error(F &&fn) {
    bool threw = false;
    try {
        std::forward<F>(fn)();
    } catch (const std::logic_error &) {
        threw = true;
    }
    CHECK(threw);
}

} // namespace

void test_geometry_rejects_op_that_does_not_divide() {
    expect_logic_error([] { Geometry(8, 4, 3, 1, 3); });
    expect_logic_error([] { Geometry(64, 32, 10000, 1, 6); });
    expect_logic_error([] { Geometry(4, 4, 3, 1, 0); });
}

void test_locked_geometries() {
    const Geometry demo;
    CHECK(demo.blocks == 64);
    CHECK(demo.pages_per_block == 32);
    CHECK(demo.endurance == 10000);
    CHECK(demo.op_numerator == 1);
    CHECK(demo.op_denominator == 4);
    CHECK(demo.physical_pages() == 2048);
    CHECK(demo.logical_pages() == 1536);

    const Geometry tight(64, 32, 10000, 1, 8);
    CHECK(tight.physical_pages() == 2048);
    CHECK(tight.logical_pages() == 1792);

    const Geometry tiny(8, 4, 10000, 1, 4);
    CHECK(tiny.physical_pages() == 32);
    CHECK(tiny.logical_pages() == 24);
}

void test_fresh_nand() {
    const Nand nand(sample());
    CHECK(nand.programs() == 0);
    CHECK(nand.erases() == 0);
    CHECK(nand.reads() == 0);
    CHECK(nand.time_units() == 0);
    CHECK(nand.min_erase() == 0);
    CHECK(nand.max_erase() == 0);
    CHECK(nand.free_blocks() == 4);
    for (int block = 0; block < 4; ++block) {
        CHECK(nand.in_free_pool(block));
        CHECK(nand.erase_count(block) == 0);
        CHECK(nand.write_cursor(block) == 0);
        for (int page = 0; page < 4; ++page) {
            CHECK(nand.page_state(Phys{block, page}) == PageState::Free);
        }
    }
}

void test_program_order_counters_and_timing() {
    Nand nand(sample());
    nand.program(Phys{1, 0}, 10);
    CHECK(nand.page_state(Phys{1, 0}) == PageState::Valid);
    CHECK(nand.stored_lba(Phys{1, 0}) == 10);
    CHECK(nand.write_cursor(1) == 1);
    CHECK(!nand.in_free_pool(1));
    CHECK(nand.programs() == 1);
    CHECK(nand.time_units() == 20);
    CHECK(nand.erase_count(1) == 0);

    nand.program(Phys{1, 1}, 11);
    CHECK(nand.page_state(Phys{1, 1}) == PageState::Valid);
    CHECK(nand.stored_lba(Phys{1, 1}) == 11);
    CHECK(nand.write_cursor(1) == 2);
    CHECK(nand.programs() == 2);
    CHECK(nand.time_units() == 40);
    CHECK(nand.reads() == 0);
    CHECK(nand.erases() == 0);
}

void test_double_program() {
    Nand nand(sample());
    nand.program(Phys{0, 0}, 4);
    expect_logic_error([&] { nand.program(Phys{0, 0}, 5); });
    CHECK(nand.page_state(Phys{0, 0}) == PageState::Valid);
    CHECK(nand.stored_lba(Phys{0, 0}) == 4);
    CHECK(nand.programs() == 1);
    CHECK(nand.time_units() == 20);
    CHECK(nand.write_cursor(0) == 1);
}

void test_program_hole() {
    Nand nand(sample());
    expect_logic_error([&] { nand.program(Phys{0, 1}, 1); });
    CHECK(nand.page_state(Phys{0, 0}) == PageState::Free);
    CHECK(nand.page_state(Phys{0, 1}) == PageState::Free);
    CHECK(nand.programs() == 0);
    CHECK(nand.time_units() == 0);
    CHECK(nand.write_cursor(0) == 0);
    CHECK(nand.in_free_pool(0));
}

void test_program_out_of_range() {
    Nand nand(sample());
    expect_logic_error([&] { nand.program(Phys{0, 4}, 1); });
    expect_logic_error([&] { nand.program(Phys{0, -1}, 1); });
    expect_logic_error([&] { nand.program(Phys{4, 0}, 1); });
    expect_logic_error([&] { nand.program(Phys{-1, 0}, 1); });
    CHECK(nand.programs() == 0);
    CHECK(nand.time_units() == 0);
}

void test_factory_program_skips_erase() {
    Nand nand(sample());
    nand.program(Phys{2, 0}, 9);
    CHECK(nand.erase_count(2) == 0);
    CHECK(nand.erases() == 0);
    CHECK(nand.programs() == 1);
}

void test_invalidate() {
    Nand nand(sample());
    nand.program(Phys{0, 0}, 15);
    nand.invalidate(Phys{0, 0});
    CHECK(nand.page_state(Phys{0, 0}) == PageState::Invalid);
    CHECK(nand.stored_lba(Phys{0, 0}) == 15);
    CHECK(nand.programs() == 1);
    CHECK(nand.reads() == 0);
    CHECK(nand.erases() == 0);
    CHECK(nand.time_units() == 20);
    expect_logic_error([&] { (void)nand.read(Phys{0, 0}); });
    expect_logic_error([&] { nand.invalidate(Phys{0, 0}); });
    expect_logic_error([&] { nand.invalidate(Phys{0, 1}); });
    CHECK(nand.reads() == 0);
    CHECK(nand.time_units() == 20);
    CHECK(nand.page_state(Phys{0, 1}) == PageState::Free);
}

void test_read() {
    Nand nand(sample());
    nand.program(Phys{0, 0}, 21);
    CHECK(nand.read(Phys{0, 0}) == 21);
    CHECK(nand.reads() == 1);
    CHECK(nand.time_units() == 21);
    expect_logic_error([&] { (void)nand.read(Phys{0, 1}); });
    CHECK(nand.reads() == 1);
    CHECK(nand.time_units() == 21);
    CHECK(nand.page_state(Phys{0, 1}) == PageState::Free);
}

void test_erase_refuses_valid_page() {
    Nand nand(sample());
    nand.program(Phys{0, 0}, 7);
    nand.program(Phys{0, 1}, 8);
    nand.invalidate(Phys{0, 0});
    expect_logic_error([&] { (void)nand.erase(0); });
    CHECK(nand.page_state(Phys{0, 0}) == PageState::Invalid);
    CHECK(nand.page_state(Phys{0, 1}) == PageState::Valid);
    CHECK(nand.stored_lba(Phys{0, 1}) == 8);
    CHECK(nand.erase_count(0) == 0);
    CHECK(nand.erases() == 0);
    CHECK(nand.time_units() == 40);
    CHECK(nand.write_cursor(0) == 2);
}

void test_erase_resets_block() {
    Nand nand(sample());
    nand.program(Phys{0, 0}, 3);
    nand.program(Phys{0, 1}, 4);
    nand.invalidate(Phys{0, 0});
    nand.invalidate(Phys{0, 1});
    CHECK(nand.erase(0) == EraseResult::Erased);
    CHECK(nand.page_state(Phys{0, 0}) == PageState::Free);
    CHECK(nand.page_state(Phys{0, 1}) == PageState::Free);
    expect_logic_error([&] { (void)nand.stored_lba(Phys{0, 0}); });
    CHECK(nand.write_cursor(0) == 0);
    CHECK(nand.erase_count(0) == 1);
    CHECK(nand.erases() == 1);
    CHECK(nand.time_units() == 240);
    CHECK(!nand.in_free_pool(0));
    CHECK(nand.min_erase() == 0);
    CHECK(nand.max_erase() == 1);

    nand.program(Phys{0, 0}, 30);
    CHECK(nand.page_state(Phys{0, 0}) == PageState::Valid);
    CHECK(nand.stored_lba(Phys{0, 0}) == 30);
    CHECK(nand.erase_count(0) == 1);
}

void test_free_pool() {
    Nand nand(sample());
    CHECK(nand.free_blocks() == 4);
    nand.leave_free_pool(1);
    CHECK(!nand.in_free_pool(1));
    CHECK(nand.free_blocks() == 3);
    expect_logic_error([&] { nand.leave_free_pool(1); });
    CHECK(nand.page_state(Phys{1, 0}) == PageState::Free);
    CHECK(nand.erase_count(1) == 0);

    nand.program(Phys{1, 0}, 2);
    expect_logic_error([&] { nand.return_to_free_pool(1); });
    nand.invalidate(Phys{1, 0});
    CHECK(nand.erase(1) == EraseResult::Erased);
    CHECK(!nand.in_free_pool(1));
    nand.return_to_free_pool(1);
    CHECK(nand.in_free_pool(1));
    CHECK(nand.free_blocks() == 4);
    expect_logic_error([&] { nand.return_to_free_pool(1); });
}

void test_retirement() {
    Nand nand(sample());
    CHECK(nand.erase(0) == EraseResult::Erased);
    CHECK(nand.erase(0) == EraseResult::Erased);
    CHECK(nand.erase(0) == EraseResult::Retired);
    CHECK(nand.erase_count(0) == 3);
    CHECK(nand.erases() == 3);
    CHECK(nand.time_units() == 600);
    CHECK(!nand.in_free_pool(0));
    CHECK(nand.page_state(Phys{0, 0}) == PageState::Free);
    expect_logic_error([&] { (void)nand.erase(0); });
    expect_logic_error([&] { nand.program(Phys{0, 0}, 1); });
    expect_logic_error([&] { nand.return_to_free_pool(0); });
    CHECK(nand.erase_count(0) == 3);
    CHECK(nand.erases() == 3);
    CHECK(nand.programs() == 0);
    CHECK(nand.time_units() == 600);
    CHECK(!nand.in_free_pool(0));
}

void test_erase_range_includes_zero_and_retired() {
    Nand nand(sample());
    CHECK(nand.erase(0) == EraseResult::Erased);
    CHECK(nand.erase(0) == EraseResult::Erased);
    CHECK(nand.erase(0) == EraseResult::Retired);
    CHECK(nand.erase(1) == EraseResult::Erased);
    CHECK(nand.min_erase() == 0);
    CHECK(nand.max_erase() == 3);
    CHECK(nand.erase_count(2) == 0);
    CHECK(nand.erase_count(3) == 0);
    CHECK(nand.erase_count(0) == 3);
}
