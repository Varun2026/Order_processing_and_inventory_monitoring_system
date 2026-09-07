#ifndef CONNECTION_POOL_H
#define CONNECTION_POOL_H

#include <mysql/mysql.h>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <string>
#include <stdexcept>

// Pool of classic MySQL C API connections (MYSQL*). Worker threads borrow
// a connection with acquire() and return it with release(), avoiding the
// cost of opening a new connection per thread.
class ConnectionPool {
public:
    ConnectionPool(const std::string& host, int port,
                    const std::string& user, const std::string& password,
                    const std::string& schema, size_t poolSize) {
        for (size_t i = 0; i < poolSize; ++i) {
            MYSQL* conn = mysql_init(nullptr);
            if (!conn) throw std::runtime_error("mysql_init failed");

            if (!mysql_real_connect(conn, host.c_str(), user.c_str(),
                                     password.c_str(), schema.c_str(),
                                     port, nullptr, 0)) {
                std::string err = mysql_error(conn);
                mysql_close(conn);
                throw std::runtime_error("MySQL connect failed: " + err);
            }
            pool_.push_back(conn);
        }
    }

    ~ConnectionPool() {
        for (auto* conn : pool_) mysql_close(conn);
    }

    MYSQL* acquire() {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [this] { return !pool_.empty(); });
        MYSQL* conn = pool_.front();
        pool_.pop_front();
        return conn;
    }

    void release(MYSQL* conn) {
        {
            std::lock_guard<std::mutex> lock(mtx_);
            pool_.push_back(conn);
        }
        cv_.notify_one();
    }

private:
    std::deque<MYSQL*> pool_;
    std::mutex mtx_;
    std::condition_variable cv_;
};

class PooledConnection {
public:
    explicit PooledConnection(ConnectionPool& pool)
        : pool_(pool), conn_(pool.acquire()) {}
    ~PooledConnection() { pool_.release(conn_); }
    MYSQL* get() { return conn_; }
    PooledConnection(const PooledConnection&) = delete;
    PooledConnection& operator=(const PooledConnection&) = delete;
private:
    ConnectionPool& pool_;
    MYSQL* conn_;
};

#endif // CONNECTION_POOL_H
