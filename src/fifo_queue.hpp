#pragma once
#include <queue>
#include <mutex>
#include <condition_variable>

template<typename T>
class FIFOQueue {
    std::queue<T> q;
    std::mutex m;
    std::condition_variable cv;

public:
    void push(T v) {
        std::lock_guard<std::mutex> lk(m);
        q.push(v);
        cv.notify_one();
    }

    T pop() {
        std::unique_lock<std::mutex> lk(m);
        cv.wait(lk, [&]{ return !q.empty(); });
        T v = q.front();
        q.pop();
        return v;
    }

    size_t size() {
        std::lock_guard<std::mutex> lk(m);
        return q.size();
    }
};
