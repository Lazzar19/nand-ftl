#include "ftl/workload.hpp"

#include <cstdint>

void sequential(Ftl &ftl, int passes) {
    const auto logical = static_cast<std::uint32_t>(ftl.nand().geometry().logical_pages());
    for (int pass = 1; pass <= passes; ++pass) {
        for (std::uint32_t lba = 0; lba < logical; ++lba) {
            (void)ftl.write(lba);
        }
    }
}
