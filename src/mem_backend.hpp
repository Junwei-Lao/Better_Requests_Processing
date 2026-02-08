// mem_backend.hpp
#pragma once
#include "backend.hpp"

struct MemBackend : Backend {
    std::vector<uint8_t> process(uint64_t sig) override;
};
