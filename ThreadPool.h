#ifndef THREAD_POOL_H
#define THREAD_POOL_H

#include <vector>
#include <thread>
#include <atomic>
#include <functional>
#include "OrderQueue.h"

// Fixed-size pool of worker threads that continuously pull orders from an
// OrderQueue and hand each one to a caller-supplied processing function.
class ThreadPool {
public:
    using WorkerFn = std::function<void(const Order&)>;

    ThreadPool(OrderQueue& queue, WorkerFn workerFn)
        : queue_(queue), workerFn_(std::move(workerFn)) {}

    ~ThreadPool() { stop(); }

    void start(size_t numThreads) {
        running_.store(true);
        workers_.reserve(numThreads);
        for (size_t i = 0; i < numThreads; ++i) {
            workers_.emplace_back([this, i] { workerLoop(i); });
        }
    }

    void stop() {
        if (!running_.exchange(false)) return;
        queue_.shutdown();
        for (auto& t : workers_) {
            if (t.joinable()) t.join();
        }
        workers_.clear();
    }

private:
    void workerLoop(size_t workerId) {
        Order order;
        while (queue_.pop(order)) {
            try {
                workerFn_(order);
            } catch (const std::exception&) {
                // A single order failing must never crash the worker thread;
                // the order's status will simply remain unresolved and can be
                // inspected via the orders table / logs.
            }
        }
    }

    OrderQueue& queue_;
    WorkerFn workerFn_;
    std::vector<std::thread> workers_;
    std::atomic<bool> running_{false};
};

#endif // THREAD_POOL_H
