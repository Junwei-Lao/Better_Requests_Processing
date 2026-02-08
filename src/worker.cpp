// worker.cpp
#include "worker.hpp"
#include <unistd.h>

void start_workers_fifo(int n, FIFOQueue<Request*>& q, Backend& b) {
    for (int i = 0; i < n; i++) {
        std::thread([&]{
            while (true) {
                auto* r = q.pop();
                auto out = b.process(r->sig);
                write(r->fd, out.data(), out.size());
                close(r->fd);
                delete r;
            }
        }).detach();
    }
}

void start_workers_batch(int n, BatchQueue& q, Backend& b) {
    for (int i = 0; i < n; i++) {
        std::thread([&]{
            while (true) {
                auto batch = q.pop();
                auto out = b.process(batch.sig);
                for (auto* r : batch.reqs) {
                    write(r->fd, out.data(), out.size());
                    close(r->fd);
                    delete r;
                }
            }
        }).detach();
    }
}
