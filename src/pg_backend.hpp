#pragma once

#include "backend.hpp"

#include <cstdint>
#include <condition_variable>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <chrono>

#ifdef USE_PG
  #include <libpq-fe.h>
#endif

class PgBackend final : public Backend {
public:
    struct Options {
        std::string conninfo;              // libpq connection string
        int pool_size = 8;                 // connections in pool
        int cache_ttl_ms = 2000;           // cache entry TTL
        size_t max_cache_entries = 4096;   // cap cache size
        int max_rows_per_sig = 0;          // 0 = unlimited, else LIMIT
    };

    explicit PgBackend(Options opt);
    ~PgBackend() override;

    PgBackend(const PgBackend&) = delete;
    PgBackend& operator=(const PgBackend&) = delete;

    std::vector<uint8_t> process(uint64_t sig) override;

private:
    // ---- Cache ----
    struct CacheEntry {
        std::vector<uint8_t> value;
        uint64_t last_refresh_ns = 0;
    };

    bool cache_get(uint64_t sig, std::vector<uint8_t>& out);
    void cache_put(uint64_t sig, std::vector<uint8_t> value);
    void cache_evict_if_needed_locked();

    // ---- DB / pool ----
#ifdef USE_PG
    struct ConnHandle {
        PGconn* conn = nullptr;
        PgBackend* owner = nullptr;
        ConnHandle() = default;
        ConnHandle(PGconn* c, PgBackend* o) : conn(c), owner(o) {}
        ConnHandle(const ConnHandle&) = delete;
        ConnHandle& operator=(const ConnHandle&) = delete;
        ConnHandle(ConnHandle&& other) noexcept {
            conn = other.conn;
            owner = other.owner;
            other.conn = nullptr;
            other.owner = nullptr;
        }
        ConnHandle& operator=(ConnHandle&& other) noexcept {
            if (this != &other) {
                release();
                conn = other.conn;
                owner = other.owner;
                other.conn = nullptr;
                other.owner = nullptr;
            }
            return *this;
        }
        ~ConnHandle() { release(); }
        void release();
    };

    ConnHandle acquire_conn();

    std::vector<uint8_t> query_bucket(PGconn* conn, uint64_t sig);
    void prepare_statements(PGconn* conn);
#endif

private:
    Options opt_;

    // cache state
    std::mutex cache_mu_;
    std::unordered_map<uint64_t, CacheEntry> cache_;

    // pool state
#ifdef USE_PG
    std::mutex pool_mu_;
    std::condition_variable pool_cv_;
    std::vector<PGconn*> pool_free_;
    std::vector<PGconn*> pool_all_;

    bool prepared_ = false; // prepared statements set up on each conn
#endif

    static uint64_t now_ns();
};
