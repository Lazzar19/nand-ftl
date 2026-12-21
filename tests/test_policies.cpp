#include "check.hpp"
#include "ftl/ftl.hpp"
#include "ftl/workload.hpp"

#include <cstdint>

namespace {

void check_reads_back(Ftl &ftl) {
    const auto logical = static_cast<std::uint32_t>(ftl.nand().geometry().logical_pages());
    for (std::uint32_t lba = 0; lba < logical; ++lba) {
        CHECK(ftl.read(lba).value() == lba);
    }
}

void check_invariant_9(Policy policy) {
    Ftl ftl(Geometry(), policy);
    sequential(ftl, 1);
    const RunStats stats = ftl.stats();
    const auto logical = static_cast<std::uint64_t>(ftl.nand().geometry().logical_pages());
    CHECK(stats.accepted == logical);
    CHECK(stats.programs == logical);
    CHECK(stats.erases == 0);
    CHECK(stats.rejected == 0);
    CHECK(stats.dead_blocks == 0);
    check_reads_back(ftl);
}

void check_invariant_10(Policy policy) {
    Ftl ftl(Geometry(), policy);
    sequential(ftl, 2);
    const RunStats stats = ftl.stats();
    const auto logical = static_cast<std::uint64_t>(ftl.nand().geometry().logical_pages());
    CHECK(stats.rejected == 0);
    CHECK(stats.erases > 0);
    CHECK(stats.accepted == logical * 2);
    CHECK(stats.programs == stats.accepted);
    check_reads_back(ftl);
}

void check_comparison_finished(const RunStats &stats) {
    CHECK(stats.rejected == 0);
    CHECK(stats.dead_blocks == 0);
    CHECK(stats.accepted == static_cast<std::uint64_t>(kComparisonWrites));
}

} // namespace

void test_dynamic_and_static_invariant_9() {
    check_invariant_9(Policy::Dynamic);
    check_invariant_9(Policy::Static);
}

void test_dynamic_and_static_invariant_10() {
    check_invariant_10(Policy::Dynamic);
    check_invariant_10(Policy::Static);
}

void test_comparison_runs_finish() {
    for (Policy policy : {Policy::None, Policy::Dynamic, Policy::Static}) {
        Ftl random_ftl(Geometry(), policy);
        random_writes(random_ftl, kComparisonWrites, kSeed);
        check_comparison_finished(random_ftl.stats());

        Ftl hot_ftl(Geometry(), policy);
        hot_cold(hot_ftl, kComparisonWrites, kSeed);
        check_comparison_finished(hot_ftl.stats());
    }
}

void test_hot_cold_wear_and_static_cost() {
    Ftl none_ftl(Geometry(), Policy::None);
    hot_cold(none_ftl, kComparisonWrites, kSeed);
    Ftl dynamic_ftl(Geometry(), Policy::Dynamic);
    hot_cold(dynamic_ftl, kComparisonWrites, kSeed);
    Ftl static_ftl(Geometry(), Policy::Static);
    hot_cold(static_ftl, kComparisonWrites, kSeed);

    const RunStats none = none_ftl.stats();
    const RunStats dynamic = dynamic_ftl.stats();
    const RunStats static_stats = static_ftl.stats();

    // Observed hot/cold, seed 1, 20000 writes, demo geometry:
    // None:    max_erase 22, min_erase 9,  programs 29175, time 753300, migrations 0
    // Dynamic: max_erase 20, min_erase 7,  programs 29116, time 751720, migrations 0
    // Static:  max_erase 20, min_erase 7,  programs 29116, time 751720, migrations 0
    CHECK(none.max_erase > dynamic.max_erase);

    const int dynamic_range = dynamic.max_erase - dynamic.min_erase;
    const int static_range = static_stats.max_erase - static_stats.min_erase;
    CHECK(static_range == dynamic_range);
    CHECK(static_stats.programs == dynamic.programs);
    CHECK(static_stats.time_units == dynamic.time_units);
    CHECK(static_stats.migrations == 0);
}

void test_tight_random_amplification_exceeds_demo() {
    Ftl demo(Geometry(), Policy::Dynamic);
    random_writes(demo, kComparisonWrites, kSeed);
    Ftl tight(Geometry(64, 32, 10000, 1, 8), Policy::Dynamic);
    random_writes(tight, kComparisonWrites, kSeed);

    const RunStats demo_stats = demo.stats();
    const RunStats tight_stats = tight.stats();
    // Observed Dynamic random, seed 1, 20000 writes:
    // Demo:  programs 39481, accepted 20000
    // Tight: programs 68987, accepted 20000
    CHECK(tight_stats.programs * demo_stats.accepted > demo_stats.programs * tight_stats.accepted);
}
