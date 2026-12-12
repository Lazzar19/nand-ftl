#include "ftl/ftl.hpp"

#include <stdexcept>

Ftl::Ftl(Geometry geometry, Policy policy)
    : geometry_(geometry), policy_(policy), nand_(geometry_),
      map_(static_cast<std::size_t>(geometry_.logical_pages())) {
    if (policy_ != Policy::None) {
        throw std::logic_error("only Policy::None is implemented");
    }
}

WriteStatus Ftl::write(std::uint32_t lba) {
    if (lba >= static_cast<std::uint32_t>(geometry_.logical_pages())) {
        throw std::logic_error("lba out of range");
    }
    if (policy_ == Policy::Static) {
        try_static_migration();
    }
    if (!ensure_host_slot()) {
        ++rejected_;
        return WriteStatus::Rejected;
    }

    const Phys phys{*open_, nand_.write_cursor(*open_)};
    nand_.program(phys, lba);
    if (map_[lba].has_value()) {
        nand_.invalidate(*map_[lba]);
    }
    map_[lba] = phys;
    ++accepted_;
    return WriteStatus::Accepted;
}

std::optional<std::uint32_t> Ftl::read(std::uint32_t lba) {
    if (lba >= static_cast<std::uint32_t>(geometry_.logical_pages())) {
        throw std::logic_error("lba out of range");
    }
    if (!map_[lba].has_value()) {
        return std::nullopt;
    }
    return nand_.read(*map_[lba]);
}

RunStats Ftl::stats() const {
    RunStats stats;
    stats.accepted = accepted_;
    stats.rejected = rejected_;
    stats.programs = nand_.programs();
    stats.erases = nand_.erases();
    stats.reads = nand_.reads();
    stats.time_units = nand_.time_units();
    stats.migrations = migrations_;
    stats.min_erase = nand_.min_erase();
    stats.max_erase = nand_.max_erase();
    stats.dead_blocks = dead_blocks_;
    return stats;
}

std::optional<Phys> Ftl::mapped(std::uint32_t lba) const {
    if (lba >= static_cast<std::uint32_t>(geometry_.logical_pages())) {
        throw std::logic_error("lba out of range");
    }
    return map_[lba];
}

bool Ftl::ensure_host_slot() {
    if (open_.has_value() && nand_.write_cursor(*open_) < geometry_.pages_per_block) {
        return true;
    }

    int unsuccessful_gc = 0;
    while (true) {
        if (nand_.free_blocks() > kGcReserveBlocks) {
            const int block = select_free_block();
            if (block < 0) {
                return false;
            }
            nand_.leave_free_pool(block);
            open_ = block;
            return true;
        }
        // The host must not consume the last free block.
        if (!gc_once()) {
            ++unsuccessful_gc;
            if (unsuccessful_gc >= geometry_.blocks + 1) {
                return false;
            }
        }
    }
}

int Ftl::select_free_block() const {
    for (int block = 0; block < geometry_.blocks; ++block) {
        if (nand_.in_free_pool(block)) {
            return block;
        }
    }
    return -1;
}

bool Ftl::gc_once() { return false; }

void Ftl::try_static_migration() {}
