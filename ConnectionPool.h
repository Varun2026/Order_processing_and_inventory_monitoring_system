#ifndef CONNECTION_POOL_H
#define CONNECTION_POOL_H

#include <mysqlx/xdevapi.h>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <string>

// A simple, fixed-size pool of MySQL X DevAPI sessions.
// Worker threads call acquire() to borrow a session and release() to return
// it, instead of each thread opening its own connection (expensive) or all
// threads sharing one connection (a bottleneck / not thread-safe).
class ConnectionPool {
public:
    ConnectionPool(const std::string& host, int port,
                    const std::string& user, const std::string& password,
                    const std::string& schema, size_t poolSize) {
        for (size_t i = 0; i < poolSize; ++i) {
            auto session = std::make_shared<mysqlx::Session>(
                mysqlx::SessionOption::HOST, host,
                mysqlx::SessionOption::PORT, port,
                mysqlx::SessionOption::USER, user,
                mysqlx::SessionOption::PWD, password,
                mysqlx::SessionOption::DB, schema
            );
            pool_.push_back(session);
        }
    }

    std::shared_ptr<mysqlx::Session> acquire() {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [this] { return !pool_.empty(); });
        auto session = pool_.front();
        pool_.pop_front();
        return session;
    }

    void release(std::shared_ptr<mysqlx::Session> session) {
        {
            std::lock_guard<std::mutex> lock(mtx_);
            pool_.push_back(session);
        }
        cv_.notify_one();
    }

private:
    std::deque<std::shared_ptr<mysqlx::Session>> pool_;
    std::mutex mtx_;
    std::condition_variable cv_;
};

// RAII helper: acquires a session on construction, returns it on destruction,
// so callers never forget to release a connection back to the pool even if
// an exception is thrown mid-query.
class PooledConnection {
public:
    explicit PooledConnection(ConnectionPool& pool)
        : pool_(pool), session_(pool.acquire()) {}

    ~PooledConnection() { pool_.release(session_); }

    mysqlx::Session& get() { return *session_; }

    PooledConnection(const PooledConnection&) = delete;
    PooledConnection& operator=(const PooledConnection&) = delete;

private:
    ConnectionPool& pool_;
    std::shared_ptr<mysqlx::Session> session_;
};

#endif // CONNECTION_POOL_H
