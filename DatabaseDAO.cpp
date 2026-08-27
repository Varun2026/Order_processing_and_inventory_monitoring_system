#include "DatabaseDAO.h"
#include <iostream>

using namespace mysqlx;

std::optional<User> DatabaseDAO::findUserByUsername(const std::string& username) {
    PooledConnection conn(pool_);
    Table users = conn.get().getSchema(conn.get().getDefaultSchema().getName())
                        .getTable("users");

    RowResult result = users.select("id", "username", "role")
                             .where("username = :u")
                             .bind("u", username)
                             .execute();

    Row row = result.fetchOne();
    if (!row) {
        return std::nullopt;
    }

    User user;
    user.id = row[0].get<int64_t>();
    user.username = row[1].get<std::string>();
    user.role = roleFromString(row[2].get<std::string>());
    user.authenticated = true;
    return user;
}

void DatabaseDAO::writeAuditLog(const std::string& username, const std::string& action, const std::string& result) {
    PooledConnection conn(pool_);
    Table auditLog = conn.get().getDefaultSchema().getTable("audit_log");
    auditLog.insert("username", "action", "result", "created_at")
             .values(username, action, result, mysqlx::expr("NOW()"))
             .execute();
}

int DatabaseDAO::getStock(int itemId) {
    PooledConnection conn(pool_);
    Table inventory = conn.get().getDefaultSchema().getTable("inventory");

    RowResult result = inventory.select("stock_qty")
                                 .where("item_id = :id")
                                 .bind("id", itemId)
                                 .execute();

    Row row = result.fetchOne();
    if (!row) return -1;
    return row[0].get<int>();
}

bool DatabaseDAO::deductStock(int itemId, int qty) {
    PooledConnection conn(pool_);
    Session& session = conn.get();

    // Conditional UPDATE: only succeeds if enough stock is available.
    // Combined with InnoDB row-level locking, this is what prevents two
    // concurrent worker threads from both deducting the last unit of stock.
    session.startTransaction();
    try {
        Table inventory = session.getDefaultSchema().getTable("inventory");
        Result res = inventory.update()
                               .set("stock_qty", mysqlx::expr("stock_qty - " + std::to_string(qty)))
                               .where("item_id = :id AND stock_qty >= :qty")
                               .bind("id", itemId)
                               .bind("qty", qty)
                               .execute();

        bool success = res.getAffectedItemsCount() > 0;
        if (success) {
            session.commit();
        } else {
            session.rollback();
        }
        return success;
    } catch (...) {
        session.rollback();
        throw;
    }
}

void DatabaseDAO::addStock(int itemId, int qty) {
    PooledConnection conn(pool_);
    Table inventory = conn.get().getDefaultSchema().getTable("inventory");
    inventory.update()
             .set("stock_qty", mysqlx::expr("stock_qty + " + std::to_string(qty)))
             .where("item_id = :id")
             .bind("id", itemId)
             .execute();
}

long long DatabaseDAO::insertOrder(const Order& order) {
    PooledConnection conn(pool_);
    Table orders = conn.get().getDefaultSchema().getTable("orders");

    Result res = orders.insert("item_id", "qty", "requested_by", "status", "created_at")
                        .values(order.itemId, order.qty, order.requestedBy,
                                orderStatusToString(order.status), mysqlx::expr("NOW()"))
                        .execute();

    return static_cast<long long>(res.getAutoIncrementValue());
}

void DatabaseDAO::updateOrderStatus(long long orderId, OrderStatus status) {
    PooledConnection conn(pool_);
    Table orders = conn.get().getDefaultSchema().getTable("orders");
    orders.update()
          .set("status", orderStatusToString(status))
          .where("id = :id")
          .bind("id", static_cast<int64_t>(orderId))
          .execute();
}

std::vector<Order> DatabaseDAO::queryOrders(const std::string& fromDate, const std::string& toDate) {
    PooledConnection conn(pool_);
    Table orders = conn.get().getDefaultSchema().getTable("orders");

    RowResult result = orders.select("id", "item_id", "qty", "requested_by", "status", "created_at")
                              .where("created_at BETWEEN :from AND :to")
                              .bind("from", fromDate)
                              .bind("to", toDate)
                              .orderBy("created_at ASC")
                              .execute();

    std::vector<Order> orderList;
    for (Row row : result) {
        Order o;
        o.id = row[0].get<int64_t>();
        o.itemId = row[1].get<int>();
        o.qty = row[2].get<int>();
        o.requestedBy = row[3].get<std::string>();
        o.status = orderStatusFromString(row[4].get<std::string>());
        o.createdAt = row[5].get<std::string>();
        orderList.push_back(o);
    }
    return orderList;
}
