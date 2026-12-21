#include "ftl/ftl.hpp"

#include <stdexcept>

Ftl::Ftl(Geometry geometry, Policy policy)
    : geometry_(geometry), policy_(policy), nand_(geometry_),
      map_(static_cast<std::size_t>(geometry_.logical_pages())),
      heat_(static_cast<std::size_t>(geometry_.logical_pages())) {}

WriteStatus Ftl::write(std::uint32_t lba) {
    if (lba >= static_cast<std::uint32_t>(geometry_.logical_pages())) {
        throw std::logic_error("lba out of range");
    }
    if (policy_ == Policy::Static) {
        try_static_migration();
    }
    const Stream stream = stream_for(lba, true);
    if (!ensure_host_slot(stream)) {
        ++rejected_;
        return WriteStatus::Rejected;
    }

    const Phys phys{*frontier(stream), nand_.write_cursor(*frontier(stream))};
    nand_.program(phys, lba);
    if (map_[lba].has_value()) {
        nand_.invalidate(*map_[lba]);
    }
    map_[lba] = phys;
    ++heat_[lba];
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

bool Ftl::ensure_host_slot(Stream stream) {
    int unsuccessful_gc = 0;
    while (true) {
        if (frontier_has_room(stream)) {
            return true;
        }
        if (open_free_block(true, stream)) {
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

bool Ftl::open_free_block(bool for_host, Stream stream) {
    const int free = nand_.free_blocks();
    if (for_host) {
        if (free <= kGcReserveBlocks) {
            return false;
        }
    } else if (free < 1) {
        return false;
    }
    const int block = select_free_block();
    if (block < 0) {
        throw std::logic_error("free pool was empty");
    }
    nand_.leave_free_pool(block);
    frontier(stream) = block;
    return true;
}

int Ftl::select_free_block() const {
    int chosen = -1;
    for (int block = 0; block < geometry_.blocks; ++block) {
        if (!nand_.in_free_pool(block)) {
            continue;
        }
        if (policy_ == Policy::None) {
            return block;
        }
        if (chosen < 0 || nand_.erase_count(block) < nand_.erase_count(chosen)) {
            chosen = block;
        }
    }
    return chosen;
}

std::optional<int> Ftl::select_victim() const {
    std::optional<int> chosen;
    int most_invalid = 0;
    for (int block = 0; block < geometry_.blocks; ++block) {
        if (is_open(block)) {
            continue;
        }
        if (nand_.in_free_pool(block)) {
            continue;
        }
        if (nand_.erase_count(block) >= geometry_.endurance) {
            continue;
        }
        const int invalid = count_pages(block, PageState::Invalid);
        if (invalid == 0) {
            continue;
        }
        if (!chosen.has_value() || invalid > most_invalid) {
            chosen = block;
            most_invalid = invalid;
        }
    }
    return chosen;
}

bool Ftl::gc_once() {
    const std::optional<int> victim = select_victim();
    if (!victim.has_value()) {
        return false;
    }
    const int valid = count_pages(*victim, PageState::Valid);
    if (valid > copy_slots(*victim)) {
        return false;
    }

    for (int page = 0; page < geometry_.pages_per_block; ++page) {
        const Phys old_phys{*victim, page};
        if (nand_.page_state(old_phys) != PageState::Valid) {
            continue;
        }
        const std::uint32_t lba = nand_.stored_lba(old_phys);
        if (lba >= static_cast<std::uint32_t>(geometry_.logical_pages())) {
            throw std::logic_error("gc found an lba outside the map");
        }
        const Stream stream = stream_for(lba, false);
        if (!ensure_copy_page(stream)) {
            throw std::logic_error("gc ran out of slots after the fit check");
        }
        const Phys copied{*frontier(stream), nand_.write_cursor(*frontier(stream))};
        nand_.program(copied, lba);
        map_[lba] = copied;
        nand_.invalidate(old_phys);
    }

    const EraseResult result = nand_.erase(*victim);
    if (result == EraseResult::Erased) {
        nand_.return_to_free_pool(*victim);
    } else {
        ++dead_blocks_;
    }
    return true;
}

bool Ftl::ensure_copy_page(Stream stream) {
    if (frontier_has_room(stream)) {
        return true;
    }
    return open_free_block(false, stream);
}

int Ftl::count_pages(int block, PageState state) const {
    int count = 0;
    for (int page = 0; page < geometry_.pages_per_block; ++page) {
        if (nand_.page_state(Phys{block, page}) == state) {
            ++count;
        }
    }
    return count;
}

int Ftl::copy_slots(int victim) const {
    int slots = nand_.free_blocks() * geometry_.pages_per_block;
    if (cold_.has_value() && *cold_ != victim) {
        slots += geometry_.pages_per_block - nand_.write_cursor(*cold_);
    }
    if (hot_.has_value() && *hot_ != victim) {
        slots += geometry_.pages_per_block - nand_.write_cursor(*hot_);
    }
    return slots;
}

void Ftl::try_static_migration() {
    if (nand_.max_erase() - nand_.min_erase() < kStaticWearThreshold) {
        return;
    }

    std::optional<int> candidate;
    for (int block = 0; block < geometry_.blocks; ++block) {
        if (is_open(block)) {
            continue;
        }
        if (nand_.in_free_pool(block)) {
            continue;
        }
        if (nand_.erase_count(block) >= geometry_.endurance) {
            continue;
        }
        if (count_pages(block, PageState::Valid) == 0) {
            continue;
        }
        if (!candidate.has_value() || nand_.erase_count(block) < nand_.erase_count(*candidate)) {
            candidate = block;
        }
    }
    if (!candidate.has_value()) {
        return;
    }
    if (nand_.erase_count(*candidate) == nand_.max_erase()) {
        return;
    }

    const int valid = count_pages(*candidate, PageState::Valid);
    if (valid > copy_slots(*candidate)) {
        return;
    }

    // Migration copies use the program path and do not start another migration.
    for (int page = 0; page < geometry_.pages_per_block; ++page) {
        const Phys old_phys{*candidate, page};
        if (nand_.page_state(old_phys) != PageState::Valid) {
            continue;
        }
        const std::uint32_t lba = nand_.stored_lba(old_phys);
        if (lba >= static_cast<std::uint32_t>(geometry_.logical_pages())) {
            throw std::logic_error("migration found an lba outside the map");
        }
        if (!ensure_copy_page(Stream::Cold)) {
            throw std::logic_error("migration ran out of slots after the fit check");
        }
        const Phys copied{*cold_, nand_.write_cursor(*cold_)};
        nand_.program(copied, lba);
        map_[lba] = copied;
        nand_.invalidate(old_phys);
    }

    const EraseResult result = nand_.erase(*candidate);
    if (result == EraseResult::Erased) {
        nand_.return_to_free_pool(*candidate);
    } else {
        ++dead_blocks_;
    }
    ++migrations_;
}

std::optional<int> &Ftl::frontier(Stream stream) { return stream == Stream::Hot ? hot_ : cold_; }

const std::optional<int> &Ftl::frontier(Stream stream) const {
    return stream == Stream::Hot ? hot_ : cold_;
}

bool Ftl::is_open(int block) const {
    return (cold_.has_value() && *cold_ == block) || (hot_.has_value() && *hot_ == block);
}

Ftl::Stream Ftl::stream_for(std::uint32_t lba, bool host_write) const {
    if (policy_ != Policy::HotCold) {
        return Stream::Cold;
    }
    const std::uint32_t placed = heat_[lba] + (host_write ? 1U : 0U);
    if (placed >= static_cast<std::uint32_t>(kHotWriteThreshold)) {
        return Stream::Hot;
    }
    return Stream::Cold;
}

bool Ftl::frontier_has_room(Stream stream) const {
    const std::optional<int> &open = frontier(stream);
    return open.has_value() && nand_.write_cursor(*open) < geometry_.pages_per_block;
}
