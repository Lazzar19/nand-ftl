#pragma once

#include <stdexcept>

struct Geometry {
    int blocks = 64;
    int pages_per_block = 32;
    int endurance = 10000;
    int op_numerator = 1;
    int op_denominator = 4;

    Geometry() { validate(); }

    Geometry(int blocks_in, int pages_per_block_in, int endurance_in, int op_numerator_in,
             int op_denominator_in)
        : blocks(blocks_in), pages_per_block(pages_per_block_in), endurance(endurance_in),
          op_numerator(op_numerator_in), op_denominator(op_denominator_in) {
        validate();
    }

    int physical_pages() const { return blocks * pages_per_block; }

    int logical_pages() const {
        return physical_pages() * (op_denominator - op_numerator) / op_denominator;
    }

  private:
    void validate() const {
        if (blocks <= 0 || pages_per_block <= 0 || endurance <= 0 || op_denominator <= 0 ||
            op_numerator < 0 || op_numerator > op_denominator) {
            throw std::logic_error("invalid geometry");
        }
        const long long physical = static_cast<long long>(blocks) * pages_per_block;
        const long long usable = static_cast<long long>(op_denominator - op_numerator);
        if (usable * physical % op_denominator != 0) {
            throw std::logic_error("op does not divide physical page count");
        }
    }
};
