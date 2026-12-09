#pragma once

enum class PageState { Free, Valid, Invalid };

enum class EraseResult { Erased, Retired };

struct Phys {
    int block;
    int page;
};
