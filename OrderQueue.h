#ifndef ORDER_QUEUE_H
#define ORDER_QUEUE_H

#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include "Order.h"

// Thread-safe producer-consumer queue.
// Producers (CLI thread) call push(); consumers (worker threads) call pop().
// pop() blocks until an order is available or shutdown() is called.
class OrderQueue {
public:
    void push(const Order& order) {
        {
            std::lock_guard<std::mutex> lock(mtx_);
            queue_.push(order);
        }
        cv_.notify_one();
    }

    // Returns false if the queue was shut down and is empty (signals workers to exit).
    bool pop(Order& outOrder) {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [this] { return !queue_.empty() || shuttingDown_.load(); });

        if (queue_.empty()) {
            return false; // shutting down and nothing left to process
        }

        outOrder = queue_.front();
        queue_.pop();
        return true;
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return queue_.size();
    }

    // Wakes up all waiting workers so they can exit once the queue drains.
    void shutdown() {
        shuttingDown_.store(true);
        cv_.notify_all();
    }

private:
    mutable std::mutex mtx_;
    std::condition_variable cv_;
    std::queue<Order> queue_;
    std::atomic<bool> shuttingDown_{false};
};

#endif // ORDER_QUEUE_H
