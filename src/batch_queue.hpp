#pragma once
#include "request.hpp"
#include "util_time.hpp"
#include <unordered_map>
#include <vector>
#include <mutex>
#include <condition_variable>

struct Batch {
    uint64_t sig;
    std::vector<Request*> reqs;
};

class BatchQueue {
    std::unordered_map<uint64_t, std::vector<Request*>> buckets;
    std::mutex m;
    std::condition_variable cv;
    size_t pending = 0;

    int batch_max;
    int low_watermark;

public:
    BatchQueue(int bm, int lw)
        : batch_max(bm), low_watermark(lw) {}

    void push(Request* r) {
        std::lock_guard<std::mutex> lk(m);
        auto& v = buckets[r->sig];
        v.push_back(r);
        pending++;
        cv.notify_one();
    }

    Batch pop() {
        std::unique_lock<std::mutex> lk(m);
        cv.wait(lk, [&]{ return pending > 0; });

        for (auto it = buckets.begin(); it != buckets.end(); ++it) {
            auto& v = it->second;
            if (pending < (size_t)low_watermark || v.size() >= (size_t)batch_max) {
                Batch b{it->first, std::move(v)};
                pending -= b.reqs.size();
                buckets.erase(it);
                return b;
            }
        }

        auto it = buckets.begin();
        Batch b{it->first, std::move(it->second)};
        pending -= b.reqs.size();
        buckets.erase(it);
        return b;
    }
};
