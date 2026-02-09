// worker.cpp
#include "worker.hpp"
#include <unistd.h>
#include <cerrno>

// ----------- safe full write -----------
static bool write_full(int fd, const char* buf, size_t len) {
    size_t off = 0;
    while (off < len) {
        ssize_t n = ::write(fd, buf + off, len - off);

        if (n > 0) {
            off += static_cast<size_t>(n);
            continue;
        }

        if (n < 0 && errno == EINTR) {
            continue; // retry
        }

        // EPIPE / ECONNRESET / other error → give up
        return false;
    }
    return true;
}

// ---------------- FIFO workers ----------------

void start_workers_fifo(int n, FIFOQueue<Request*>& q, Backend& b) {
    for (int i = 0; i < n; i++) {
        std::thread([&]{
            while (true) {
                auto* r = q.pop();

                auto out = b.process(r->sig);

                write_full(r->fd, reinterpret_cast<const char*>(out.data()), out.size());

                ::close(r->fd);
                delete r;
            }
        }).detach();
    }
}

// ---------------- Batch workers ----------------

void start_workers_batch(int n, BatchQueue& q, Backend& b) {
    for (int i = 0; i < n; i++) {
        std::thread([&]{
            while (true) {
                auto batch = q.pop();
                auto out = b.process(batch.sig);

                for (auto* r : batch.reqs) {
                    write_full(r->fd, reinterpret_cast<const char*>(out.data()), out.size());
                    ::close(r->fd);
                    delete r;
                }
            }
        }).detach();
    }
}
