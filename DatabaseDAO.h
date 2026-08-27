#ifndef DATABASE_DAO_H
#define DATABASE_DAO_H

#include <string>
#include <vector>
#include <optional>
#include "Order.h"
#include "User.h"
#include "ConnectionPool.h"

// The only class permitted to speak directly to MySQL.
// Every other module (InventoryManager, OrderManager, ReportGenerator, RBAC)
// goes through this class rather than opening its own queries.
class DatabaseDAO {
public:
    explicit DatabaseDAO(ConnectionPool& pool) : pool_(pool) {}

    // ---- Users / RBAC ----
    std::optional<User> findUserByUsername(const std::string& username);
    void writeAuditLog(const std::string& username, const std::string& action, const std::string& result);

    // ---- Inventory ----
    int getStock(int itemId);                          // returns -1 if item not found
    bool deductStock(int itemId, int qty);              // atomic UPDATE ... WHERE stock_qty >= qty
    void addStock(int itemId, int qty);

    // ---- Orders ----
    long long insertOrder(const Order& order);
    void updateOrderStatus(long long orderId, OrderStatus status);
    std::vector<Order> queryOrders(const std::string& fromDate, const std::string& toDate);

private:
    ConnectionPool& pool_;
};

#endif // DATABASE_DAO_H
