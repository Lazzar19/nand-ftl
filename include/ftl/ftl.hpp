#pragma once

#include "ftl/nand.hpp"

#include <cstdint>
#include <optional>
#include <vector>

constexpr int kGcReserveBlocks = 1;
constexpr int kStaticWearThreshold = 20;
constexpr int kHotWriteThreshold = 4;

enum class Policy { None, Dynamic, Static, HotCold };

enum class WriteStatus { Accepted, Rejected };

struct RunStats {
    std::uint64_t accepted;
    std::uint64_t rejected;
    std::uint64_t programs;
    std::uint64_t erases;
    std::uint64_t reads;
    std::uint64_t time_units;
    std::uint64_t migrations;
    int min_erase;
    int max_erase;
    int dead_blocks;
};

class Ftl {
  public:
    Ftl(Geometry geometry, Policy policy);

    [[nodiscard]] WriteStatus write(std::uint32_t lba);
    [[nodiscard]] std::optional<std::uint32_t> read(std::uint32_t lba);
    [[nodiscard]] RunStats stats() const;
    [[nodiscard]] std::optional<Phys> mapped(std::uint32_t lba) const;
    [[nodiscard]] const Nand &nand() const { return nand_; }

  private:
    enum class Stream { Cold, Hot };

    [[nodiscard]] bool ensure_host_slot(Stream stream);
    [[nodiscard]] bool open_free_block(bool for_host, Stream stream);
    [[nodiscard]] int select_free_block() const;
    [[nodiscard]] std::optional<int> select_victim() const;
    [[nodiscard]] bool gc_once();
    [[nodiscard]] bool ensure_copy_page(Stream stream);
    [[nodiscard]] int count_pages(int block, PageState state) const;
    [[nodiscard]] int copy_slots(int victim) const;
    void try_static_migration();
    [[nodiscard]] std::optional<int> &frontier(Stream stream);
    [[nodiscard]] const std::optional<int> &frontier(Stream stream) const;
    [[nodiscard]] bool is_open(int block) const;
    [[nodiscard]] Stream stream_for(std::uint32_t lba, bool host_write) const;
    [[nodiscard]] bool frontier_has_room(Stream stream) const;

    Geometry geometry_;
    Policy policy_;
    Nand nand_;
    std::vector<std::optional<Phys>> map_;
    std::vector<std::uint32_t> heat_;
    std::optional<int> cold_;
    std::optional<int> hot_;
    std::uint64_t accepted_ = 0;
    std::uint64_t rejected_ = 0;
    std::uint64_t migrations_ = 0;
    int dead_blocks_ = 0;
};
