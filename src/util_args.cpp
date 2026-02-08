// util_args.cpp
#include "util_args.hpp"
#include <cstring>

Config parse_args(int argc, char** argv) {
    Config c;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--mode") && i+1 < argc)
            c.batch = strcmp(argv[++i], "batch") == 0;
        else if (!strcmp(argv[i], "--threads"))
            c.threads = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--batch-max"))
            c.batch_max = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--low-watermark"))
            c.low_watermark = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--batch-timeout-us"))
            c.batch_timeout_us = atoi(argv[++i]);
    }
    return c;
}
