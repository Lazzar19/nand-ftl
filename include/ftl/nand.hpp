#pragma once

#include "ftl/geometry.hpp"
#include "ftl/types.hpp"

#include <cstdint>
#include <vector>

class Nand {
  public:
    explicit Nand(Geometry geometry);

    void program(Phys phys, std::uint32_t lba);
    void invalidate(Phys phys);
    [[nodiscard]] std::uint32_t read(Phys phys);
    [[nodiscard]] EraseResult erase(int block);

    void leave_free_pool(int block);
    void return_to_free_pool(int block);

    [[nodiscard]] PageState page_state(Phys phys) const;
    [[nodiscard]] std::uint32_t stored_lba(Phys phys) const;
    [[nodiscard]] int write_cursor(int block) const;
    [[nodiscard]] int erase_count(int block) const;
    [[nodiscard]] bool in_free_pool(int block) const;
    [[nodiscard]] int free_blocks() const;

    [[nodiscard]] std::uint64_t programs() const { return programs_; }
    [[nodiscard]] std::uint64_t erases() const { return erases_; }
    [[nodiscard]] std::uint64_t reads() const { return reads_; }
    [[nodiscard]] std::uint64_t time_units() const { return time_units_; }
    [[nodiscard]] int min_erase() const;
    [[nodiscard]] int max_erase() const;
    [[nodiscard]] const Geometry &geometry() const { return geometry_; }

  private:
    struct Page {
        PageState state = PageState::Free;
        std::uint32_t lba = 0;
    };

    struct Block {
        std::vector<Page> pages;
        int erase_count = 0;
        int cursor = 0;
        bool retired = false;
        bool in_free_pool = true;
    };

    Block &block_at(int block);
    const Block &block_at(int block) const;
    void check_page(Phys phys) const;

    Geometry geometry_;
    std::vector<Block> blocks_;
    std::uint64_t programs_ = 0;
    std::uint64_t erases_ = 0;
    std::uint64_t reads_ = 0;
    std::uint64_t time_units_ = 0;
};
