#include "ftl/ftl.hpp"
#include "ftl/report.hpp"
#include "ftl/workload.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct Options {
    std::string policy = "all";
    std::string workload = "all";
    int writes = kComparisonWrites;
    int passes = 1;
    std::uint32_t seed = kSeed;
    int op_numerator = 1;
    int op_denominator = 4;
    int endurance = 10000;
};

bool parse_int(std::string_view text, int &value) {
    if (text.empty()) {
        return false;
    }
    std::size_t index = 0;
    if (text[0] == '-') {
        return false;
    }
    long parsed = 0;
    for (; index < text.size(); ++index) {
        if (text[index] < '0' || text[index] > '9') {
            return false;
        }
        parsed = parsed * 10 + (text[index] - '0');
        if (parsed > 1000000000L) {
            return false;
        }
    }
    value = static_cast<int>(parsed);
    return true;
}

bool parse_seed(std::string_view text, std::uint32_t &value) {
    int parsed = 0;
    if (!parse_int(text, parsed)) {
        return false;
    }
    value = static_cast<std::uint32_t>(parsed);
    return true;
}

int fail(const std::string &message) {
    std::cerr << message << '\n';
    return 2;
}

bool known_policy(std::string_view policy) {
    return policy == "none" || policy == "dynamic" || policy == "static" || policy == "hotcold" ||
           policy == "all";
}

bool known_workload(std::string_view workload) {
    return workload == "sequential" || workload == "random" || workload == "hotcold" ||
           workload == "all";
}

Policy policy_from_name(std::string_view name) {
    if (name == "none") {
        return Policy::None;
    }
    if (name == "dynamic") {
        return Policy::Dynamic;
    }
    if (name == "static") {
        return Policy::Static;
    }
    return Policy::HotCold;
}

void run_workload(Ftl &ftl, std::string_view workload, const Options &options) {
    if (workload == "sequential") {
        sequential(ftl, options.passes);
        return;
    }
    if (workload == "random") {
        random_writes(ftl, options.writes, options.seed);
        return;
    }
    hot_cold(ftl, options.writes, options.seed);
}

} // namespace

int main(int argc, char **argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (i + 1 >= argc) {
            return fail("missing value for flag");
        }
        const std::string_view value = argv[++i];
        if (flag == "--policy") {
            if (!known_policy(value)) {
                return fail("unknown policy");
            }
            options.policy = std::string(value);
        } else if (flag == "--workload") {
            if (!known_workload(value)) {
                return fail("unknown workload");
            }
            options.workload = std::string(value);
        } else if (flag == "--writes") {
            if (!parse_int(value, options.writes)) {
                return fail("non-numeric writes");
            }
        } else if (flag == "--passes") {
            if (!parse_int(value, options.passes)) {
                return fail("non-numeric passes");
            }
        } else if (flag == "--seed") {
            if (!parse_seed(value, options.seed)) {
                return fail("non-numeric seed");
            }
        } else if (flag == "--op") {
            if (value == "0.25") {
                options.op_numerator = 1;
                options.op_denominator = 4;
            } else if (value == "0.125") {
                options.op_numerator = 1;
                options.op_denominator = 8;
            } else {
                return fail("unknown op");
            }
        } else if (flag == "--endurance") {
            if (!parse_int(value, options.endurance) || options.endurance <= 0) {
                return fail("non-numeric endurance");
            }
        } else {
            return fail("unknown flag");
        }
    }

    const std::vector<std::string> policies =
        options.policy == "all" ? std::vector<std::string>{"none", "dynamic", "static", "hotcold"}
                                : std::vector<std::string>{options.policy};
    const std::vector<std::string> workloads =
        options.workload == "all" ? std::vector<std::string>{"sequential", "random", "hotcold"}
                                  : std::vector<std::string>{options.workload};

    std::cout << report_header() << '\n';
    for (const std::string &policy : policies) {
        for (const std::string &workload : workloads) {
            Ftl ftl(
                Geometry(64, 32, options.endurance, options.op_numerator, options.op_denominator),
                policy_from_name(policy));
            run_workload(ftl, workload, options);
            std::cout << format_report(policy, workload, ftl.stats()) << '\n';
        }
    }
    return 0;
}
