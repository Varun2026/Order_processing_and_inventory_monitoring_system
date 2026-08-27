#ifndef ORDER_H
#define ORDER_H

#include <string>
#include "OrderStatus.h"

struct Order {
    long long id = -1;          // -1 until persisted / assigned
    int itemId = 0;
    int qty = 0;
    std::string requestedBy;    // username of the Order Manager who submitted it
    OrderStatus status = OrderStatus::PENDING;
    std::string createdAt;      // ISO-8601 timestamp, set by DB or at creation time
};

#endif // ORDER_H
