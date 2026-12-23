#pragma once

#include "ftl/ftl.hpp"

#include <string>
#include <string_view>

[[nodiscard]] std::string report_header();
[[nodiscard]] std::string format_report(std::string_view policy, std::string_view workload,
                                        const RunStats &stats);
