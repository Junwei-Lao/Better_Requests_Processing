// server.cpp
#include "server.hpp"
#include "fifo_queue.hpp"
#include "batch_queue.hpp"
#include "worker.hpp"
#include "mem_backend.hpp"
#include "util_time.hpp"

#include <netinet/in.h>
#include <unistd.h>
#include <cstring>

void run_server(const Config& cfg) {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in addr{AF_INET, htons(9090), INADDR_ANY};
    bind(s, (sockaddr*)&addr, sizeof(addr));
    listen(s, 128);

    MemBackend backend;

    FIFOQueue<Request*> fifo;
    BatchQueue batch(cfg.batch_max, cfg.low_watermark);

    if (cfg.batch)
        start_workers_batch(cfg.threads, batch, backend);
    else
        start_workers_fifo(cfg.threads, fifo, backend);

    while (true) {
        int fd = accept(s, nullptr, nullptr);
        char buf[1024];
        int n = read(fd, buf, sizeof(buf) - 1);
        buf[n] = '\0';

        char* p = strstr(buf, "sig=");
        uint64_t sig = 0;
        if (p) sig = strtoull(p + 4, nullptr, 10);


        auto* r = new Request{sig, fd, now_ns()};
        if (cfg.batch)
            batch.push(r);
        else
            fifo.push(r);
    }
}
