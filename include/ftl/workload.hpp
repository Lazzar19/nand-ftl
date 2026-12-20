#pragma once

#include "ftl/ftl.hpp"

#include <cstdint>

constexpr int kComparisonWrites = 20000;
constexpr std::uint32_t kSeed = 1;

void sequential(Ftl &ftl, int passes);
void random_writes(Ftl &ftl, int writes, std::uint32_t seed);
void hot_cold(Ftl &ftl, int writes, std::uint32_t seed);
