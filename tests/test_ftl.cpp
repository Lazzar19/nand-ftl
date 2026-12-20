#include "check.hpp"
#include "ftl/ftl.hpp"
#include "ftl/workload.hpp"

#include <cstdint>
#include <stdexcept>
#include <utility>

namespace {

Geometry tight_pages() { return Geometry(4, 2, 100, 1, 4); }

template <typename F> void expect_logic_error(F &&fn) {
    bool threw = false;
    try {
        std::forward<F>(fn)();
    } catch (const std::logic_error &) {
        threw = true;
    }
    CHECK(threw);
}

int valid_pages_with_lba(const Nand &nand, std::uint32_t lba) {
    int found = 0;
    for (int block = 0; block < nand.geometry().blocks; ++block) {
        for (int page = 0; page < nand.geometry().pages_per_block; ++page) {
            const Phys phys{block, page};
            if (nand.page_state(phys) == PageState::Valid && nand.stored_lba(phys) == lba) {
                ++found;
            }
        }
    }
    return found;
}

} // namespace

void test_unwritten_read_is_empty() {
    Ftl ftl(tight_pages(), Policy::None);
    CHECK(!ftl.read(0).has_value());
    CHECK(!ftl.mapped(0).has_value());
    CHECK(ftl.write(0) == WriteStatus::Accepted);
    CHECK(ftl.read(0).value() == 0);
    CHECK(!ftl.read(1).has_value());
}

void test_out_of_range_lba_throws() {
    Ftl ftl(tight_pages(), Policy::None);
    const auto lba = static_cast<std::uint32_t>(ftl.nand().geometry().logical_pages());
    expect_logic_error([&] { (void)ftl.write(lba); });
    expect_logic_error([&] { (void)ftl.read(lba); });
    expect_logic_error([&] { (void)ftl.mapped(lba); });
    const RunStats stats = ftl.stats();
    CHECK(stats.accepted == 0);
    CHECK(stats.rejected == 0);
    CHECK(stats.programs == 0);
}

void test_none_appends_on_lowest_free_block() {
    Ftl ftl(tight_pages(), Policy::None);
    CHECK(ftl.write(0) == WriteStatus::Accepted);
    CHECK(ftl.write(1) == WriteStatus::Accepted);
    CHECK(ftl.mapped(0).value().block == 0);
    CHECK(ftl.mapped(0).value().page == 0);
    CHECK(ftl.mapped(1).value().block == 0);
    CHECK(ftl.mapped(1).value().page == 1);
    CHECK(!ftl.nand().in_free_pool(0));

    CHECK(ftl.write(2) == WriteStatus::Accepted);
    CHECK(ftl.mapped(2).value().block == 1);
    CHECK(ftl.mapped(2).value().page == 0);
    CHECK(ftl.nand().in_free_pool(2));
    CHECK(ftl.nand().in_free_pool(3));
}

void test_overwrite_invalidates_old_page() {
    Ftl ftl(tight_pages(), Policy::None);
    CHECK(ftl.write(0) == WriteStatus::Accepted);
    const Phys first = ftl.mapped(0).value();
    CHECK(ftl.write(0) == WriteStatus::Accepted);
    const Phys second = ftl.mapped(0).value();

    CHECK(first.block != second.block || first.page != second.page);
    CHECK(ftl.nand().page_state(first) == PageState::Invalid);
    CHECK(ftl.nand().stored_lba(first) == 0);
    CHECK(ftl.nand().page_state(second) == PageState::Valid);
    CHECK(ftl.nand().stored_lba(second) == 0);
    CHECK(ftl.read(0).value() == 0);
    CHECK(valid_pages_with_lba(ftl.nand(), 0) == 1);

    const RunStats stats = ftl.stats();
    CHECK(stats.accepted == 2);
    CHECK(stats.rejected == 0);
    CHECK(stats.programs == 2);
    CHECK(stats.erases == 0);
}

void test_rejected_write_leaves_the_map() {
    Ftl ftl(tight_pages(), Policy::None);
    const int logical = ftl.nand().geometry().logical_pages();
    for (int lba = 0; lba < logical; ++lba) {
        CHECK(ftl.write(static_cast<std::uint32_t>(lba)) == WriteStatus::Accepted);
    }
    const Phys kept = ftl.mapped(0).value();
    const auto read_before = ftl.read(0);
    const auto programs_before = ftl.stats().programs;

    CHECK(ftl.write(0) == WriteStatus::Rejected);
    CHECK(ftl.mapped(0).value().block == kept.block);
    CHECK(ftl.mapped(0).value().page == kept.page);
    CHECK(ftl.nand().page_state(kept) == PageState::Valid);
    CHECK(ftl.read(0).value() == read_before.value());
    CHECK(ftl.stats().programs == programs_before);
    CHECK(ftl.stats().accepted == static_cast<std::uint64_t>(logical));
    CHECK(ftl.stats().rejected == 1);
    CHECK(ftl.stats().accepted + ftl.stats().rejected == static_cast<std::uint64_t>(logical) + 1);
    CHECK(ftl.stats().erases == 0);
    CHECK(ftl.stats().dead_blocks == 0);
    CHECK(ftl.nand().free_blocks() == kGcReserveBlocks);
    CHECK(ftl.nand().in_free_pool(3));
}

void test_sequential_fill_invariant_9() {
    Ftl ftl(Geometry(), Policy::None);
    const auto logical = static_cast<std::uint32_t>(ftl.nand().geometry().logical_pages());
    for (std::uint32_t lba = 0; lba < logical; ++lba) {
        CHECK(ftl.write(lba) == WriteStatus::Accepted);
    }

    const RunStats stats = ftl.stats();
    CHECK(stats.accepted == logical);
    CHECK(stats.programs == logical);
    CHECK(stats.erases == 0);
    CHECK(stats.rejected == 0);
    CHECK(stats.dead_blocks == 0);
    CHECK(stats.migrations == 0);

    for (std::uint32_t lba = 0; lba < logical; ++lba) {
        CHECK(ftl.read(lba).value() == lba);
        const Phys phys = ftl.mapped(lba).value();
        CHECK(ftl.nand().page_state(phys) == PageState::Valid);
        CHECK(ftl.nand().stored_lba(phys) == lba);
    }
}

void test_sequential_two_passes_reclaim() {
    Ftl ftl(Geometry(), Policy::None);
    sequential(ftl, 2);

    const RunStats stats = ftl.stats();
    CHECK(stats.rejected == 0);
    CHECK(stats.erases > 0);
    const auto logical = static_cast<std::uint32_t>(ftl.nand().geometry().logical_pages());
    CHECK(stats.accepted == static_cast<std::uint64_t>(logical) * 2);
    for (std::uint32_t lba = 0; lba < logical; ++lba) {
        CHECK(ftl.read(lba).value() == lba);
    }
    CHECK(stats.programs == stats.accepted);
}

void test_greedy_victim_is_the_block_with_more_invalid_pages() {
    Ftl ftl(Geometry(8, 4, 10000, 1, 4), Policy::None);
    const auto logical = static_cast<std::uint32_t>(ftl.nand().geometry().logical_pages());
    for (std::uint32_t lba = 0; lba < logical; ++lba) {
        CHECK(ftl.write(lba) == WriteStatus::Accepted);
    }
    CHECK(ftl.write(0) == WriteStatus::Accepted);
    CHECK(ftl.write(1) == WriteStatus::Accepted);
    CHECK(ftl.write(2) == WriteStatus::Accepted);
    CHECK(ftl.write(4) == WriteStatus::Accepted);
    CHECK(ftl.nand().erase_count(0) == 0);
    CHECK(ftl.nand().erase_count(1) == 0);

    CHECK(ftl.write(8) == WriteStatus::Accepted);
    CHECK(ftl.nand().erase_count(0) == 1);
    CHECK(ftl.nand().erase_count(1) == 0);
    CHECK(ftl.nand().in_free_pool(0));
    CHECK(ftl.read(3).value() == 3);
    CHECK(ftl.mapped(3).value().block != 0);
    CHECK(ftl.read(5).value() == 5);
    CHECK(ftl.mapped(5).value().block == 1);
}

void test_short_life_retires_and_rejects() {
    Ftl ftl(Geometry(8, 4, 3, 1, 4), Policy::None);
    const auto logical = static_cast<std::uint32_t>(ftl.nand().geometry().logical_pages());
    CHECK(logical == 24);

    bool rejected = false;
    for (int step = 0; step < 20000 && !rejected; ++step) {
        const auto lba = static_cast<std::uint32_t>(step % static_cast<int>(logical));
        const auto previous = ftl.read(lba);
        const WriteStatus status = ftl.write(lba);
        if (status == WriteStatus::Rejected) {
            rejected = true;
            CHECK(ftl.read(lba) == previous);
            CHECK(ftl.stats().rejected >= 1);
        }
    }

    CHECK(rejected);
    CHECK(ftl.stats().dead_blocks > 0);
    for (std::uint32_t lba = 0; lba < logical; ++lba) {
        if (ftl.mapped(lba).has_value()) {
            CHECK(ftl.read(lba).value() == lba);
        }
    }
}
