// server.cpp
#include "server.hpp"
#include "fifo_queue.hpp"
#include "batch_queue.hpp"
#include "worker.hpp"
#include "mem_backend.hpp"
#include "pg_backend.hpp"
#include "util_time.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <iostream>
#include <memory>

// ---------- graceful shutdown ----------
static std::atomic<bool> g_stop{false};
static int g_listen_fd = -1;

static void handle_signal(int) {
    g_stop.store(true, std::memory_order_relaxed);
    if (g_listen_fd >= 0) {
        ::close(g_listen_fd); // unblock accept()
        g_listen_fd = -1;
    }
}

void run_server(const Config& cfg) {
    std::cout << "[server] Starting...\n" << std::flush;

    // -------------------------
    // Socket setup
    // -------------------------
    int s = ::socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) {
        perror("socket");
        return;
    }
    g_listen_fd = s;

    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    int opt = 1;

    // allow fast restart after benchmark runs
    if (::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt(SO_REUSEADDR)");
    }

#ifdef SO_REUSEPORT
    ::setsockopt(s, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));
#endif

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(cfg.port));

    // ---------- bind host handling ----------
    if (cfg.host == "0.0.0.0" || cfg.host.empty() || cfg.host == "*") {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        if (::inet_pton(AF_INET, cfg.host.c_str(), &addr.sin_addr) != 1) {
            std::cerr << "[server] Invalid host '" << cfg.host
                      << "', falling back to INADDR_ANY\n";
            addr.sin_addr.s_addr = INADDR_ANY;
        }
    }

    if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        perror("bind");
        ::close(s);
        g_listen_fd = -1;
        return;
    }

    if (::listen(s, 128) < 0) {
        perror("listen");
        ::close(s);
        g_listen_fd = -1;
        return;
    }

    std::cout << "[server] Bound and listening on "
              << cfg.host << ":" << cfg.port << "\n" << std::flush;

    // -------------------------
    // Backend selection
    // -------------------------
    std::unique_ptr<Backend> backend;

    if (cfg.backend == "pg") {
#ifdef USE_PG
        PgBackend::Options popt;
        popt.conninfo = cfg.pg_conninfo;
        popt.pool_size = cfg.pg_pool_size;
        popt.cache_ttl_ms = cfg.pg_cache_ttl_ms;
        popt.max_cache_entries = cfg.pg_max_cache_entries;
        popt.max_rows_per_sig = cfg.pg_max_rows_per_sig;

        backend = std::make_unique<PgBackend>(popt);
        std::cout << "[server] Using PostgreSQL backend\n";
#else
        std::cerr << "[server] Built without PostgreSQL support\n";
        ::close(s);
        g_listen_fd = -1;
        return;
#endif
    } else {
        backend = std::make_unique<MemBackend>();
        std::cout << "[server] Using in-memory backend\n";
    }

    std::cout << std::flush;

    // -------------------------
    // Queues
    // -------------------------
    FIFOQueue<Request*> fifo;
    BatchQueue batch(cfg.batch_max, cfg.low_watermark, cfg.batch_timeout_us);

    // -------------------------
    // Workers
    // -------------------------
    if (cfg.batch)
        start_workers_batch(cfg.threads, batch, *backend);
    else
        start_workers_fifo(cfg.threads, fifo, *backend);

    std::cout << "[server] Workers started\n" << std::flush;

    // -------------------------
    // Accept loop
    // -------------------------
    while (!g_stop.load(std::memory_order_relaxed)) {
        int fd = ::accept(s, nullptr, nullptr);

        if (fd < 0) {
            if (g_stop.load()) break;
            if (errno == EINTR) continue;
            perror("accept");
            continue;
        }

        char buf[1024];
        int n = static_cast<int>(::read(fd, buf, sizeof(buf) - 1));

        if (n <= 0) {
            ::close(fd);
            continue;
        }

        buf[n] = '\0';

        char* p = std::strstr(buf, "sig=");
        uint64_t sig = 0;
        if (p) sig = std::strtoull(p + 4, nullptr, 10);

        auto* r = new Request{sig, fd, now_ns()};

        if (cfg.batch)
            batch.push(r);
        else
            fifo.push(r);
    }

    if (g_listen_fd >= 0) {
        ::close(g_listen_fd);
        g_listen_fd = -1;
    }

    std::cout << "[server] Shutdown\n" << std::flush;
}
