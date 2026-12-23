#include "ftl/report.hpp"

#include <iomanip>
#include <sstream>

std::string report_header() {
    return "policy    workload   accepted  rejected  programs  erases  waf    min  max  dead  time";
}

std::string format_report(std::string_view policy, std::string_view workload,
                          const RunStats &stats) {
    const double waf = stats.accepted == 0 ? 0.0
                                           : static_cast<double>(stats.programs) /
                                                 static_cast<double>(stats.accepted);
    std::ostringstream out;
    out << policy << "  " << workload << "  " << stats.accepted << "  " << stats.rejected << "  "
        << stats.programs << "  " << stats.erases << "  " << std::fixed << std::setprecision(3)
        << waf << "  " << stats.min_erase << "  " << stats.max_erase << "  " << stats.dead_blocks
        << "  " << stats.time_units;
    return out.str();
}
