#ifndef ORDER_MANAGER_H
#define ORDER_MANAGER_H

#include "Order.h"
#include "DatabaseDAO.h"
#include "InventoryManager.h"
#include <iostream>

// Owns the order lifecycle: creation, processing, and status transitions.
// This is the class invoked by each ThreadPool worker for every order it
// pops off the OrderQueue.
class OrderManager {
public:
    OrderManager(DatabaseDAO& dao, InventoryManager& inventory)
        : dao_(dao), inventory_(inventory) {}

    // Called by the CLI (producer side) to persist the initial order record
    // before it is pushed onto the OrderQueue.
    Order createOrder(int itemId, int qty, const std::string& requestedBy) {
        Order order;
        order.itemId = itemId;
        order.qty = qty;
        order.requestedBy = requestedBy;
        order.status = OrderStatus::PENDING;
        order.id = dao_.insertOrder(order);
        return order;
    }

    // Called by a worker thread once it pops the order from the queue.
    void processOrder(const Order& order) {
        dao_.updateOrderStatus(order.id, OrderStatus::PROCESSING);

        bool success = inventory_.checkAndDeduct(order.itemId, order.qty);

        if (success) {
            dao_.updateOrderStatus(order.id, OrderStatus::FULFILLED);
            std::cout << "[Order #" << order.id << "] FULFILLED "
                      << "(item " << order.itemId << ", qty " << order.qty << ")\n";
        } else {
            dao_.updateOrderStatus(order.id, OrderStatus::REJECTED);
            std::cout << "[Order #" << order.id << "] REJECTED "
                      << "(insufficient stock for item " << order.itemId << ")\n";
        }
    }

private:
    DatabaseDAO& dao_;
    InventoryManager& inventory_;
};

#endif // ORDER_MANAGER_H
