#pragma once
#include "request.hpp"
#include "util_time.hpp"
#include <unordered_map>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <algorithm>
#include <climits>
#include <chrono>

struct Batch {
    uint64_t sig;
    std::vector<Request*> reqs;
};

class BatchQueue {
    struct BucketInfo {
        std::vector<Request*> reqs;
        uint64_t first_arrival_ns;  // timestamp of first request in this bucket
    };
    
    std::unordered_map<uint64_t, BucketInfo> buckets;
    std::mutex m;
    std::condition_variable cv;
    size_t pending = 0;

    int batch_max;
    int low_watermark;
    uint64_t batch_timeout_us;

public:
    BatchQueue(int bm, int lw, uint64_t timeout_us)
        : batch_max(bm), low_watermark(lw), batch_timeout_us(timeout_us) {}

    void push(Request* r) {
        std::lock_guard<std::mutex> lk(m);
        auto& bucket = buckets[r->sig];
        
        // If this is the first request in the bucket, record its arrival time
        if (bucket.reqs.empty()) {
            bucket.first_arrival_ns = r->arrival_ns;
        }
        
        bucket.reqs.push_back(r);
        pending++;
        cv.notify_one();
    }

    Batch pop() {
        std::unique_lock<std::mutex> lk(m);
        
        // Wait until we have at least one request
        cv.wait(lk, [&]{ return pending > 0; });

        uint64_t now = now_ns();
        uint64_t timeout_ns = batch_timeout_us * 1000ULL;  // convert us to ns
        
        // Find the oldest bucket (for FIFO behavior)
        auto oldest_it = buckets.end();
        uint64_t oldest_time = UINT64_MAX;
        
        // First pass: check for immediate processing conditions
        for (auto it = buckets.begin(); it != buckets.end(); ++it) {
            const auto& bucket = it->second;
            const auto& v = bucket.reqs;
            
            // Process immediately if:
            // 1. Bucket is full (reached batch_max)
            // 2. Total pending is below low_watermark (low traffic - FIFO mode)
            if (v.size() >= (size_t)batch_max || pending < (size_t)low_watermark) {
                Batch b{it->first, std::move(bucket.reqs)};
                pending -= b.reqs.size();
                buckets.erase(it);
                return b;
            }
            
            // Track oldest bucket for timeout/FIFO processing
            if (bucket.first_arrival_ns < oldest_time) {
                oldest_time = bucket.first_arrival_ns;
                oldest_it = it;
            }
        }
        
        // Second pass: check for timeout
        if (oldest_it != buckets.end()) {
            uint64_t age_ns = now - oldest_it->second.first_arrival_ns;
            if (age_ns >= timeout_ns) {
                // Process oldest bucket that has timed out
                Batch b{oldest_it->first, std::move(oldest_it->second.reqs)};
                pending -= b.reqs.size();
                buckets.erase(oldest_it);
                return b;
            }
        }
        
        // If no immediate conditions met and no timeout, wait with timeout
        // This ensures we wake up when timeout expires or new requests arrive
        if (oldest_it != buckets.end()) {
            uint64_t remaining_ns = timeout_ns - (now - oldest_it->second.first_arrival_ns);
            auto timeout_time = std::chrono::steady_clock::now() + 
                               std::chrono::nanoseconds(remaining_ns);
            
            bool timed_out = !cv.wait_until(lk, timeout_time, [&]{ 
                // Re-check conditions after wakeup
                if (pending == 0) return false;
                
                // Check if any bucket is ready
                for (auto it = buckets.begin(); it != buckets.end(); ++it) {
                    const auto& bucket = it->second;
                    const auto& v = bucket.reqs;
                    if (v.size() >= (size_t)batch_max || pending < (size_t)low_watermark) {
                        return true;
                    }
                }
                
                // Check timeout
                uint64_t current_now = now_ns();
                for (auto it = buckets.begin(); it != buckets.end(); ++it) {
                    uint64_t age_ns = current_now - it->second.first_arrival_ns;
                    if (age_ns >= timeout_ns) {
                        return true;
                    }
                }
                
                return false;
            });
            
            // If we timed out, we must process a batch now
            if (timed_out && pending > 0) {
                // Find oldest bucket and process it
                oldest_it = buckets.begin();
                for (auto it = buckets.begin(); it != buckets.end(); ++it) {
                    if (it->second.first_arrival_ns < oldest_it->second.first_arrival_ns) {
                        oldest_it = it;
                    }
                }
                if (oldest_it != buckets.end()) {
                    Batch b{oldest_it->first, std::move(oldest_it->second.reqs)};
                    pending -= b.reqs.size();
                    buckets.erase(oldest_it);
                    return b;
                }
            }
        } else {
            // Fallback: should not happen, but handle gracefully
            // If we have pending but no buckets, something is wrong - process anyway
            if (pending > 0 && !buckets.empty()) {
                // Process the first available bucket
                auto it = buckets.begin();
                Batch b{it->first, std::move(it->second.reqs)};
                pending -= b.reqs.size();
                buckets.erase(it);
                return b;
            }
            cv.wait(lk, [&]{ return pending > 0; });
        }
        
        // After wait, find and process the appropriate bucket
        // Priority: full buckets > low watermark > timeout > oldest
        // Note: pending should be > 0 here since we waited for it
        
        for (auto it = buckets.begin(); it != buckets.end(); ++it) {
            const auto& bucket = it->second;
            const auto& v = bucket.reqs;
            
            if (v.size() >= (size_t)batch_max || pending < (size_t)low_watermark) {
                Batch b{it->first, std::move(bucket.reqs)};
                pending -= b.reqs.size();
                buckets.erase(it);
                return b;
            }
        }
        
        // Check for timeout again
        now = now_ns();
        oldest_it = buckets.end();
        oldest_time = UINT64_MAX;
        for (auto it = buckets.begin(); it != buckets.end(); ++it) {
            uint64_t age_ns = now - it->second.first_arrival_ns;
            if (age_ns >= timeout_ns) {
                if (it->second.first_arrival_ns < oldest_time) {
                    oldest_time = it->second.first_arrival_ns;
                    oldest_it = it;
                }
            }
        }
        
        if (oldest_it != buckets.end()) {
            Batch b{oldest_it->first, std::move(oldest_it->second.reqs)};
            pending -= b.reqs.size();
            buckets.erase(oldest_it);
            return b;
        }
        
        // Last resort: return oldest bucket (FIFO)
        if (!buckets.empty()) {
            oldest_it = buckets.begin();
            for (auto it = buckets.begin(); it != buckets.end(); ++it) {
                if (it->second.first_arrival_ns < oldest_it->second.first_arrival_ns) {
                    oldest_it = it;
                }
            }
            
            Batch b{oldest_it->first, std::move(oldest_it->second.reqs)};
            pending -= b.reqs.size();
            buckets.erase(oldest_it);
            return b;
        }
        
        // Should never reach here, but handle gracefully
        cv.wait(lk, [&]{ return pending > 0; });
        return pop();
    }
};
