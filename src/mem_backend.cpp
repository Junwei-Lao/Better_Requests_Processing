// mem_backend.cpp
#include "mem_backend.hpp"

std::vector<uint8_t> MemBackend::process(uint64_t sig) {
    volatile uint64_t x = sig;
    for (int i = 0; i < 10000; i++)
        x = x * 1315423911u + 1;
    return std::vector<uint8_t>(8, (uint8_t)x);
}
