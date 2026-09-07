#include "DatabaseDAO.h"
#include <mysql/mysql.h>
#include <sstream>
#include <stdexcept>

static void checkErr(MYSQL* conn, const std::string& context) {
    std::string err = mysql_error(conn);
    if (!err.empty()) throw std::runtime_error(context + ": " + err);
}

std::optional<User> DatabaseDAO::findUserByUsername(const std::string& username) {
    PooledConnection pc(pool_);
    MYSQL* conn = pc.get();

    char escaped[256];
    mysql_real_escape_string(conn, escaped, username.c_str(), username.size());

    std::ostringstream q;
    q << "SELECT id, username, role FROM users WHERE username = '" << escaped << "'";
    if (mysql_query(conn, q.str().c_str())) { checkErr(conn, "findUserByUsername"); return std::nullopt; }

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return std::nullopt;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (!row) { mysql_free_result(res); return std::nullopt; }

    User user;
    user.id = std::stoll(row[0]);
    user.username = row[1];
    user.role = roleFromString(row[2]);
    user.authenticated = true;
    mysql_free_result(res);
    return user;
}

void DatabaseDAO::writeAuditLog(const std::string& username, const std::string& action, const std::string& result) {
    PooledConnection pc(pool_);
    MYSQL* conn = pc.get();

    char u[256], a[256], r[64];
    mysql_real_escape_string(conn, u, username.c_str(), username.size());
    mysql_real_escape_string(conn, a, action.c_str(), action.size());
    mysql_real_escape_string(conn, r, result.c_str(), result.size());

    std::ostringstream q;
    q << "INSERT INTO audit_log (username, action, result, created_at) VALUES ('"
      << u << "', '" << a << "', '" << r << "', NOW())";
    mysql_query(conn, q.str().c_str());
}

int DatabaseDAO::getStock(int itemId) {
    PooledConnection pc(pool_);
    MYSQL* conn = pc.get();

    std::ostringstream q;
    q << "SELECT stock_qty FROM inventory WHERE item_id = " << itemId;
    if (mysql_query(conn, q.str().c_str())) return -1;

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return -1;
    MYSQL_ROW row = mysql_fetch_row(res);
    int stock = row ? std::stoi(row[0]) : -1;
    mysql_free_result(res);
    return stock;
}

bool DatabaseDAO::deductStock(int itemId, int qty) {
    PooledConnection pc(pool_);
    MYSQL* conn = pc.get();

    std::ostringstream q;
    q << "UPDATE inventory SET stock_qty = stock_qty - " << qty
      << " WHERE item_id = " << itemId << " AND stock_qty >= " << qty;
    if (mysql_query(conn, q.str().c_str())) return false;

    return mysql_affected_rows(conn) > 0;
}

void DatabaseDAO::addStock(int itemId, int qty) {
    PooledConnection pc(pool_);
    MYSQL* conn = pc.get();

    std::ostringstream q;
    q << "UPDATE inventory SET stock_qty = stock_qty + " << qty
      << " WHERE item_id = " << itemId;
    mysql_query(conn, q.str().c_str());
}

long long DatabaseDAO::insertOrder(const Order& order) {
    PooledConnection pc(pool_);
    MYSQL* conn = pc.get();

    char rb[256];
    mysql_real_escape_string(conn, rb, order.requestedBy.c_str(), order.requestedBy.size());

    std::ostringstream q;
    q << "INSERT INTO orders (item_id, qty, requested_by, status, created_at) VALUES ("
      << order.itemId << ", " << order.qty << ", '" << rb << "', '"
      << orderStatusToString(order.status) << "', NOW())";

    if (mysql_query(conn, q.str().c_str())) { checkErr(conn, "insertOrder"); return -1; }
    return static_cast<long long>(mysql_insert_id(conn));
}

void DatabaseDAO::updateOrderStatus(long long orderId, OrderStatus status) {
    PooledConnection pc(pool_);
    MYSQL* conn = pc.get();

    std::ostringstream q;
    q << "UPDATE orders SET status = '" << orderStatusToString(status)
      << "' WHERE id = " << orderId;
    mysql_query(conn, q.str().c_str());
}

std::vector<Order> DatabaseDAO::queryOrders(const std::string& fromDate, const std::string& toDate) {
    PooledConnection pc(pool_);
    MYSQL* conn = pc.get();

    char f[64], t[64];
    mysql_real_escape_string(conn, f, fromDate.c_str(), fromDate.size());
    mysql_real_escape_string(conn, t, toDate.c_str(), toDate.size());

    std::ostringstream q;
    q << "SELECT id, item_id, qty, requested_by, status, created_at FROM orders "
      << "WHERE created_at BETWEEN '" << f << "' AND '" << t << "' ORDER BY created_at ASC";

    std::vector<Order> orders;
    if (mysql_query(conn, q.str().c_str())) { checkErr(conn, "queryOrders"); return orders; }

    MYSQL_RES* res = mysql_store_result(conn);
    if (!res) return orders;

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res)) != nullptr) {
        Order o;
        o.id = std::stoll(row[0]);
        o.itemId = std::stoi(row[1]);
        o.qty = std::stoi(row[2]);
        o.requestedBy = row[3];
        o.status = orderStatusFromString(row[4]);
        o.createdAt = row[5];
        orders.push_back(o);
    }
    mysql_free_result(res);
    return orders;
}
