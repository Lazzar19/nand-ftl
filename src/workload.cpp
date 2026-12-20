#include "ftl/workload.hpp"

#include <cstdint>
#include <random>

void sequential(Ftl &ftl, int passes) {
    const auto logical = static_cast<std::uint32_t>(ftl.nand().geometry().logical_pages());
    for (int pass = 1; pass <= passes; ++pass) {
        for (std::uint32_t lba = 0; lba < logical; ++lba) {
            (void)ftl.write(lba);
        }
    }
}

void random_writes(Ftl &ftl, int writes, std::uint32_t seed) {
    const auto logical = static_cast<std::uint32_t>(ftl.nand().geometry().logical_pages());
    std::mt19937 rng(seed);
    std::uniform_int_distribution<std::uint32_t> dist(0, logical - 1);
    for (int i = 0; i < writes; ++i) {
        (void)ftl.write(dist(rng));
    }
}

void hot_cold(Ftl &ftl, int writes, std::uint32_t seed) {
    const auto logical = static_cast<std::uint32_t>(ftl.nand().geometry().logical_pages());
    const auto hot_span = logical / 10;
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> gate_dist(0, 9);
    std::uniform_int_distribution<std::uint32_t> hot_dist(0, hot_span - 1);
    std::uniform_int_distribution<std::uint32_t> cold_dist(hot_span, logical - 1);
    for (int i = 0; i < writes; ++i) {
        const int gate = gate_dist(rng);
        const std::uint32_t lba = gate != 0 ? hot_dist(rng) : cold_dist(rng);
        (void)ftl.write(lba);
    }
}
