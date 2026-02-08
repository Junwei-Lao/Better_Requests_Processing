// util_args.hpp
#pragma once
#include <string>

struct Config {
    bool batch = false;
    int threads = 4;
    int batch_max = 32;
    int low_watermark = 64;
    int batch_timeout_us = 200;
};

Config parse_args(int argc, char** argv);
