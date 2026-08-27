#ifndef INVENTORY_MANAGER_H
#define INVENTORY_MANAGER_H

#include <mutex>
#include "DatabaseDAO.h"

// Thread-safe wrapper around inventory operations.
// The in-process mutex guards the check-then-deduct sequence so that two
// worker threads racing on the same item cannot both pass the stock check
// before either has deducted -- this is on top of (not instead of) the
// database-level conditional UPDATE in DatabaseDAO::deductStock, which is
// the final line of defense if this process ever runs multiple instances.
class InventoryManager {
public:
    explicit InventoryManager(DatabaseDAO& dao) : dao_(dao) {}

    bool checkStock(int itemId, int qty) {
        std::lock_guard<std::mutex> lock(mtx_);
        int available = dao_.getStock(itemId);
        return available >= qty;
    }

    // Checks and deducts atomically with respect to other threads in this
    // process. Returns false if insufficient stock (order should be rejected).
    bool checkAndDeduct(int itemId, int qty) {
        std::lock_guard<std::mutex> lock(mtx_);
        int available = dao_.getStock(itemId);
        if (available < qty) {
            return false;
        }
        return dao_.deductStock(itemId, qty);
    }

    void addStock(int itemId, int qty) {
        std::lock_guard<std::mutex> lock(mtx_);
        dao_.addStock(itemId, qty);
    }

private:
    DatabaseDAO& dao_;
    std::mutex mtx_;
};

#endif // INVENTORY_MANAGER_H
