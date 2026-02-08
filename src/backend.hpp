#pragma once
#include <vector>
#include <cstdint>

struct Backend {
    virtual std::vector<uint8_t> process(uint64_t sig) = 0;
    virtual ~Backend() = default;
};
