#include "DatabaseDAO.h"
#include <mysql/mysql.h>
#include <iostream>
#include <cstring>
#include <stdexcept>

// Small RAII wrapper around MYSQL_STMT so every prepared statement is
// closed automatically, even on exceptions.
namespace {
class Stmt {
public:
    Stmt(MYSQL* conn, const std::string& sql) {
        stmt_ = mysql_stmt_init(conn);
        if (!stmt_) throw std::runtime_error("mysql_stmt_init failed");
        if (mysql_stmt_prepare(stmt_, sql.c_str(), sql.size()) != 0) {
            std::string err = mysql_stmt_error(stmt_);
            mysql_stmt_close(stmt_);
            throw std::runtime_error("mysql_stmt_prepare failed: " + err);
        }
    }
    ~Stmt() { if (stmt_) mysql_stmt_close(stmt_); }
    MYSQL_STMT* raw() { return stmt_; }

    Stmt(const Stmt&) = delete;
    Stmt& operator=(const Stmt&) = delete;

private:
    MYSQL_STMT* stmt_ = nullptr;
};
} // namespace

std::optional<User> DatabaseDAO::findUserByUsername(const std::string& username) {
    PooledConnection conn(pool_);
    Stmt stmt(conn.get(), "SELECT id, username, role FROM users WHERE username = ?");

    MYSQL_BIND bind[1] = {};
    unsigned long unameLen = username.size();
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = const_cast<char*>(username.c_str());
    bind[0].buffer_length = unameLen;
    bind[0].length = &unameLen;

    if (mysql_stmt_bind_param(stmt.raw(), bind) != 0) {
        throw std::runtime_error(mysql_stmt_error(stmt.raw()));
    }
    if (mysql_stmt_execute(stmt.raw()) != 0) {
        throw std::runtime_error(mysql_stmt_error(stmt.raw()));
    }

    int64_t id;
    char unameBuf[256] = {};
    char roleBuf[64] = {};
    unsigned long unameOutLen = 0, roleOutLen = 0;

    MYSQL_BIND resultBind[3] = {};
    resultBind[0].buffer_type = MYSQL_TYPE_LONGLONG;
    resultBind[0].buffer = &id;

    resultBind[1].buffer_type = MYSQL_TYPE_STRING;
    resultBind[1].buffer = unameBuf;
    resultBind[1].buffer_length = sizeof(unameBuf);
    resultBind[1].length = &unameOutLen;

    resultBind[2].buffer_type = MYSQL_TYPE_STRING;
    resultBind[2].buffer = roleBuf;
    resultBind[2].buffer_length = sizeof(roleBuf);
    resultBind[2].length = &roleOutLen;

    if (mysql_stmt_bind_result(stmt.raw(), resultBind) != 0) {
        throw std::runtime_error(mysql_stmt_error(stmt.raw()));
    }

    if (mysql_stmt_fetch(stmt.raw()) != 0) {
        return std::nullopt; // no row (MYSQL_NO_DATA) or a fetch error
    }

    User user;
    user.id = id;
    user.username = std::string(unameBuf, unameOutLen);
    user.role = roleFromString(std::string(roleBuf, roleOutLen));
    user.authenticated = true;
    return user;
}

void DatabaseDAO::writeAuditLog(const std::string& username, const std::string& action, const std::string& result) {
    PooledConnection conn(pool_);
    Stmt stmt(conn.get(),
        "INSERT INTO audit_log (username, action, result, created_at) VALUES (?, ?, ?, NOW())");

    MYSQL_BIND bind[3] = {};
    unsigned long uLen = username.size(), aLen = action.size(), rLen = result.size();

    bind[0] = {}; bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = const_cast<char*>(username.c_str()); bind[0].buffer_length = uLen; bind[0].length = &uLen;

    bind[1] = {}; bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = const_cast<char*>(action.c_str()); bind[1].buffer_length = aLen; bind[1].length = &aLen;

    bind[2] = {}; bind[2].buffer_type = MYSQL_TYPE_STRING;
    bind[2].buffer = const_cast<char*>(result.c_str()); bind[2].buffer_length = rLen; bind[2].length = &rLen;

    if (mysql_stmt_bind_param(stmt.raw(), bind) != 0 || mysql_stmt_execute(stmt.raw()) != 0) {
        throw std::runtime_error(mysql_stmt_error(stmt.raw()));
    }
}

int DatabaseDAO::getStock(int itemId) {
    PooledConnection conn(pool_);
    Stmt stmt(conn.get(), "SELECT stock_qty FROM inventory WHERE item_id = ?");

    MYSQL_BIND bind[1] = {};
    bind[0].buffer_type = MYSQL_TYPE_LONG;
    bind[0].buffer = &itemId;

    if (mysql_stmt_bind_param(stmt.raw(), bind) != 0 || mysql_stmt_execute(stmt.raw()) != 0) {
        throw std::runtime_error(mysql_stmt_error(stmt.raw()));
    }

    int stockQty = -1;
    MYSQL_BIND resultBind[1] = {};
    resultBind[0].buffer_type = MYSQL_TYPE_LONG;
    resultBind[0].buffer = &stockQty;

    if (mysql_stmt_bind_result(stmt.raw(), resultBind) != 0) {
        throw std::runtime_error(mysql_stmt_error(stmt.raw()));
    }
    if (mysql_stmt_fetch(stmt.raw()) != 0) {
        return -1; // not found
    }
    return stockQty;
}

bool DatabaseDAO::deductStock(int itemId, int qty) {
    PooledConnection conn(pool_);
    MYSQL* raw = conn.get();

    // Conditional UPDATE: only succeeds if enough stock is available.
    // Combined with InnoDB row-level locking, this is what prevents two
    // concurrent worker threads from both deducting the last unit of stock.
    if (mysql_query(raw, "START TRANSACTION") != 0) {
        throw std::runtime_error(mysql_error(raw));
    }

    try {
        Stmt stmt(raw,
            "UPDATE inventory SET stock_qty = stock_qty - ? "
            "WHERE item_id = ? AND stock_qty >= ?");

        MYSQL_BIND bind[3] = {};
        bind[0].buffer_type = MYSQL_TYPE_LONG; bind[0].buffer = &qty;
        bind[1].buffer_type = MYSQL_TYPE_LONG; bind[1].buffer = &itemId;
        bind[2].buffer_type = MYSQL_TYPE_LONG; bind[2].buffer = &qty;

        if (mysql_stmt_bind_param(stmt.raw(), bind) != 0 || mysql_stmt_execute(stmt.raw()) != 0) {
            throw std::runtime_error(mysql_stmt_error(stmt.raw()));
        }

        bool success = mysql_stmt_affected_rows(stmt.raw()) > 0;
        if (success) {
            mysql_query(raw, "COMMIT");
        } else {
            mysql_query(raw, "ROLLBACK");
        }
        return success;
    } catch (...) {
        mysql_query(raw, "ROLLBACK");
        throw;
    }
}

void DatabaseDAO::addStock(int itemId, int qty) {
    PooledConnection conn(pool_);
    Stmt stmt(conn.get(), "UPDATE inventory SET stock_qty = stock_qty + ? WHERE item_id = ?");

    MYSQL_BIND bind[2] = {};
    bind[0].buffer_type = MYSQL_TYPE_LONG; bind[0].buffer = &qty;
    bind[1].buffer_type = MYSQL_TYPE_LONG; bind[1].buffer = &itemId;

    if (mysql_stmt_bind_param(stmt.raw(), bind) != 0 || mysql_stmt_execute(stmt.raw()) != 0) {
        throw std::runtime_error(mysql_stmt_error(stmt.raw()));
    }
}

long long DatabaseDAO::insertOrder(const Order& order) {
    PooledConnection conn(pool_);
    Stmt stmt(conn.get(),
        "INSERT INTO orders (item_id, qty, requested_by, status, created_at) "
        "VALUES (?, ?, ?, ?, NOW())");

    int itemId = order.itemId;
    int qty = order.qty;
    std::string requestedBy = order.requestedBy;
    std::string status = orderStatusToString(order.status);
    unsigned long rbLen = requestedBy.size(), stLen = status.size();

    MYSQL_BIND bind[4] = {};
    bind[0].buffer_type = MYSQL_TYPE_LONG; bind[0].buffer = &itemId;
    bind[1].buffer_type = MYSQL_TYPE_LONG; bind[1].buffer = &qty;
    bind[2].buffer_type = MYSQL_TYPE_STRING;
    bind[2].buffer = const_cast<char*>(requestedBy.c_str());
    bind[2].buffer_length = rbLen; bind[2].length = &rbLen;
    bind[3].buffer_type = MYSQL_TYPE_STRING;
    bind[3].buffer = const_cast<char*>(status.c_str());
    bind[3].buffer_length = stLen; bind[3].length = &stLen;

    if (mysql_stmt_bind_param(stmt.raw(), bind) != 0 || mysql_stmt_execute(stmt.raw()) != 0) {
        throw std::runtime_error(mysql_stmt_error(stmt.raw()));
    }

    return static_cast<long long>(mysql_stmt_insert_id(stmt.raw()));
}

void DatabaseDAO::updateOrderStatus(long long orderId, OrderStatus status) {
    PooledConnection conn(pool_);
    Stmt stmt(conn.get(), "UPDATE orders SET status = ? WHERE id = ?");

    std::string statusStr = orderStatusToString(status);
    unsigned long stLen = statusStr.size();

    MYSQL_BIND bind[2] = {};
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = const_cast<char*>(statusStr.c_str());
    bind[0].buffer_length = stLen; bind[0].length = &stLen;
    bind[1].buffer_type = MYSQL_TYPE_LONGLONG; bind[1].buffer = &orderId;

    if (mysql_stmt_bind_param(stmt.raw(), bind) != 0 || mysql_stmt_execute(stmt.raw()) != 0) {
        throw std::runtime_error(mysql_stmt_error(stmt.raw()));
    }
}

std::vector<Order> DatabaseDAO::queryOrders(const std::string& fromDate, const std::string& toDate) {
    PooledConnection conn(pool_);
    Stmt stmt(conn.get(),
        "SELECT id, item_id, qty, requested_by, status, created_at FROM orders "
        "WHERE created_at BETWEEN ? AND ? ORDER BY created_at ASC");

    unsigned long fromLen = fromDate.size(), toLen = toDate.size();
    MYSQL_BIND bind[2] = {};
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = const_cast<char*>(fromDate.c_str());
    bind[0].buffer_length = fromLen; bind[0].length = &fromLen;
    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = const_cast<char*>(toDate.c_str());
    bind[1].buffer_length = toLen; bind[1].length = &toLen;

    if (mysql_stmt_bind_param(stmt.raw(), bind) != 0 || mysql_stmt_execute(stmt.raw()) != 0) {
        throw std::runtime_error(mysql_stmt_error(stmt.raw()));
    }

    int64_t id; int itemId, qty;
    char requestedByBuf[256] = {}, statusBuf[64] = {}, createdAtBuf[64] = {};
    unsigned long rbOutLen = 0, stOutLen = 0, caOutLen = 0;

    MYSQL_BIND resultBind[6] = {};
    resultBind[0].buffer_type = MYSQL_TYPE_LONGLONG; resultBind[0].buffer = &id;
    resultBind[1].buffer_type = MYSQL_TYPE_LONG; resultBind[1].buffer = &itemId;
    resultBind[2].buffer_type = MYSQL_TYPE_LONG; resultBind[2].buffer = &qty;
    resultBind[3].buffer_type = MYSQL_TYPE_STRING;
    resultBind[3].buffer = requestedByBuf; resultBind[3].buffer_length = sizeof(requestedByBuf);
    resultBind[3].length = &rbOutLen;
    resultBind[4].buffer_type = MYSQL_TYPE_STRING;
    resultBind[4].buffer = statusBuf; resultBind[4].buffer_length = sizeof(statusBuf);
    resultBind[4].length = &stOutLen;
    resultBind[5].buffer_type = MYSQL_TYPE_STRING;
    resultBind[5].buffer = createdAtBuf; resultBind[5].buffer_length = sizeof(createdAtBuf);
    resultBind[5].length = &caOutLen;

    if (mysql_stmt_bind_result(stmt.raw(), resultBind) != 0) {
        throw std::runtime_error(mysql_stmt_error(stmt.raw()));
    }

    // Buffer the full result set client-side so we can iterate with fetch().
    mysql_stmt_store_result(stmt.raw());

    std::vector<Order> orderList;
    while (mysql_stmt_fetch(stmt.raw()) == 0) {
        Order o;
        o.id = id;
        o.itemId = itemId;
        o.qty = qty;
        o.requestedBy = std::string(requestedByBuf, rbOutLen);
        o.status = orderStatusFromString(std::string(statusBuf, stOutLen));
        o.createdAt = std::string(createdAtBuf, caOutLen);
        orderList.push_back(o);
    }
    return orderList;
}
