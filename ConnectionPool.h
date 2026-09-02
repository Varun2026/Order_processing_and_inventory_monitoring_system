 // CONNECTION_POOL_H
#ifndef CONNECTION_POOL_H
#define CONNECTION_POOL_H

#include <mysql/mysql.h>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <string>
#include <stdexcept>

// A simple, fixed-size pool of MySQL connections using the classic
// C API (libmysqlclient / mariadb-connector-c).
//
// NOTE ON THREADING: the classic C API requires each thread that touches
// MySQL to call mysql_thread_init() before use and mysql_thread_end() when
// the thread exits, and mysql_library_init()/mysql_library_end() once for
// the whole process. See main.cpp for where those calls belong.
class ConnectionPool {
public:
    ConnectionPool(const std::string& host, int port,
                   const std::string& user, const std::string& password,
                   const std::string& schema, size_t poolSize) {
        for (size_t i = 0; i < poolSize; ++i) {
            MYSQL* raw = mysql_init(nullptr);
            if (!raw) {
                throw std::runtime_error("mysql_init failed");
            }
            if (!mysql_real_connect(raw, host.c_str(), user.c_str(),
                                     password.c_str(), schema.c_str(),
                                     static_cast<unsigned int>(port),
                                     nullptr, 0)) {
                std::string err = mysql_error(raw);
                mysql_close(raw);
                throw std::runtime_error("mysql_real_connect failed: " + err);
            }
            // Reconnect automatically if the server drops an idle connection.
            bool reconnect = true;
            mysql_options(raw, MYSQL_OPT_RECONNECT, &reconnect);

            pool_.push_back(std::shared_ptr<MYSQL>(raw, [](MYSQL* c) {
                mysql_close(c);
            }));
        }
    }

    std::shared_ptr<MYSQL> acquire() {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [this] { return !pool_.empty(); });
        auto conn = pool_.front();
        pool_.pop_front();
        return conn;
    }

    void release(std::shared_ptr<MYSQL> conn) {
        {
            std::lock_guard<std::mutex> lock(mtx_);
            pool_.push_back(conn);
        }
        cv_.notify_one();
    }

private:
    std::deque<std::shared_ptr<MYSQL>> pool_;
    std::mutex mtx_;
    std::condition_variable cv_;
};

// RAII helper: acquires a connection on construction, returns it on
// destruction, so callers never forget to release a connection back to the
// pool even if an exception is thrown mid-query.
class PooledConnection {
public:
    explicit PooledConnection(ConnectionPool& pool)
        : pool_(pool), conn_(pool.acquire()) {}

    ~PooledConnection() { pool_.release(conn_); }

    MYSQL* get() { return conn_.get(); }

    PooledConnection(const PooledConnection&) = delete;
    PooledConnection& operator=(const PooledConnection&) = delete;

private:
    ConnectionPool& pool_;
    std::shared_ptr<MYSQL> conn_;
};

#endif // CONNECTION_POOL_H
