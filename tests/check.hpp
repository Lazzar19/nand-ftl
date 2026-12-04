#pragma once

#include <exception>
#include <string>

class CheckFailure : public std::exception {
  public:
    CheckFailure(const char *file, int line, const char *condition)
        : message_(std::string(file) + ":" + std::to_string(line) + ": " + condition) {}

    const char *what() const noexcept override { return message_.c_str(); }

  private:
    std::string message_;
};

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            throw CheckFailure(__FILE__, __LINE__, #cond);                                         \
        }                                                                                          \
    } while (0)
