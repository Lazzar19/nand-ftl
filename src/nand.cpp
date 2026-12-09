#include "ftl/nand.hpp"

#include <stdexcept>

namespace {

constexpr std::uint64_t kReadTime = 1;
constexpr std::uint64_t kProgramTime = 20;
constexpr std::uint64_t kEraseTime = 200;

} // namespace

Nand::Nand(Geometry geometry) : geometry_(geometry) {
    blocks_.resize(static_cast<std::size_t>(geometry_.blocks));
    for (Block &block : blocks_) {
        block.pages.resize(static_cast<std::size_t>(geometry_.pages_per_block));
    }
}

void Nand::program(Phys phys, std::uint32_t lba) {
    Block &block = block_at(phys.block);
    if (block.retired) {
        throw std::logic_error("program on retired block");
    }
    check_page(phys);
    if (block.pages[static_cast<std::size_t>(phys.page)].state != PageState::Free) {
        throw std::logic_error("page is not free");
    }
    if (phys.page != block.cursor) {
        throw std::logic_error("program hole");
    }
    for (int earlier = 0; earlier < phys.page; ++earlier) {
        if (block.pages[static_cast<std::size_t>(earlier)].state == PageState::Free) {
            throw std::logic_error("program hole");
        }
    }

    Page &page = block.pages[static_cast<std::size_t>(phys.page)];
    page.state = PageState::Valid;
    page.lba = lba;
    block.cursor = phys.page + 1;
    block.in_free_pool = false;
    ++programs_;
    time_units_ += kProgramTime;
}

void Nand::invalidate(Phys phys) {
    Block &block = block_at(phys.block);
    check_page(phys);
    Page &page = block.pages[static_cast<std::size_t>(phys.page)];
    if (page.state != PageState::Valid) {
        throw std::logic_error("invalidate requires a valid page");
    }
    page.state = PageState::Invalid;
}

std::uint32_t Nand::read(Phys phys) {
    Block &block = block_at(phys.block);
    check_page(phys);
    Page &page = block.pages[static_cast<std::size_t>(phys.page)];
    if (page.state != PageState::Valid) {
        throw std::logic_error("read requires a valid page");
    }
    ++reads_;
    time_units_ += kReadTime;
    return page.lba;
}

EraseResult Nand::erase(int block_index) {
    Block &block = block_at(block_index);
    if (block.retired) {
        throw std::logic_error("erase on retired block");
    }
    for (const Page &page : block.pages) {
        if (page.state == PageState::Valid) {
            throw std::logic_error("erase of a block with a valid page");
        }
    }

    for (Page &page : block.pages) {
        page.state = PageState::Free;
        page.lba = 0;
    }
    block.cursor = 0;
    ++block.erase_count;
    ++erases_;
    time_units_ += kEraseTime;
    block.in_free_pool = false;
    if (block.erase_count == geometry_.endurance) {
        // Retirement: this block stays out of the free pool.
        block.retired = true;
        return EraseResult::Retired;
    }
    return EraseResult::Erased;
}

void Nand::leave_free_pool(int block_index) {
    Block &block = block_at(block_index);
    if (block.retired || !block.in_free_pool) {
        throw std::logic_error("block is not a free block");
    }
    block.in_free_pool = false;
}

void Nand::return_to_free_pool(int block_index) {
    Block &block = block_at(block_index);
    if (block.retired || block.in_free_pool || block.cursor != 0) {
        throw std::logic_error("block cannot return to the free pool");
    }
    for (const Page &page : block.pages) {
        if (page.state != PageState::Free) {
            throw std::logic_error("block cannot return to the free pool");
        }
    }
    block.in_free_pool = true;
}

PageState Nand::page_state(Phys phys) const {
    const Block &block = block_at(phys.block);
    check_page(phys);
    return block.pages[static_cast<std::size_t>(phys.page)].state;
}

std::uint32_t Nand::stored_lba(Phys phys) const {
    const Block &block = block_at(phys.block);
    check_page(phys);
    const Page &page = block.pages[static_cast<std::size_t>(phys.page)];
    if (page.state == PageState::Free) {
        throw std::logic_error("free page has no lba");
    }
    return page.lba;
}

int Nand::write_cursor(int block_index) const { return block_at(block_index).cursor; }

int Nand::erase_count(int block_index) const { return block_at(block_index).erase_count; }

bool Nand::in_free_pool(int block_index) const { return block_at(block_index).in_free_pool; }

int Nand::free_blocks() const {
    int count = 0;
    for (const Block &block : blocks_) {
        if (block.in_free_pool) {
            ++count;
        }
    }
    return count;
}

int Nand::min_erase() const {
    int lowest = blocks_.front().erase_count;
    for (const Block &block : blocks_) {
        if (block.erase_count < lowest) {
            lowest = block.erase_count;
        }
    }
    return lowest;
}

int Nand::max_erase() const {
    int highest = blocks_.front().erase_count;
    for (const Block &block : blocks_) {
        if (block.erase_count > highest) {
            highest = block.erase_count;
        }
    }
    return highest;
}

Nand::Block &Nand::block_at(int block_index) {
    if (block_index < 0 || block_index >= geometry_.blocks) {
        throw std::logic_error("block out of range");
    }
    return blocks_[static_cast<std::size_t>(block_index)];
}

const Nand::Block &Nand::block_at(int block_index) const {
    if (block_index < 0 || block_index >= geometry_.blocks) {
        throw std::logic_error("block out of range");
    }
    return blocks_[static_cast<std::size_t>(block_index)];
}

void Nand::check_page(Phys phys) const {
    if (phys.page < 0 || phys.page >= geometry_.pages_per_block) {
        throw std::logic_error("page out of range");
    }
}
