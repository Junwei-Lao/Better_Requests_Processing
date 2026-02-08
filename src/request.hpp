#pragma once
#include <cstdint>

struct Request {
    uint64_t sig;
    int fd;
    uint64_t arrival_ns;
};
