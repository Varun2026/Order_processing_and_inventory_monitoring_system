#ifndef ORDER_STATUS_H
#define ORDER_STATUS_H

#include <string>

enum class OrderStatus {
    PENDING,
    PROCESSING,
    FULFILLED,
    REJECTED
};

inline std::string orderStatusToString(OrderStatus status) {
    switch (status) {
        case OrderStatus::PENDING:    return "PENDING";
        case OrderStatus::PROCESSING: return "PROCESSING";
        case OrderStatus::FULFILLED:  return "FULFILLED";
        case OrderStatus::REJECTED:   return "REJECTED";
    }
    return "UNKNOWN";
}

inline OrderStatus orderStatusFromString(const std::string& s) {
    if (s == "PENDING")    return OrderStatus::PENDING;
    if (s == "PROCESSING") return OrderStatus::PROCESSING;
    if (s == "FULFILLED")  return OrderStatus::FULFILLED;
    if (s == "REJECTED")   return OrderStatus::REJECTED;
    return OrderStatus::PENDING;
}

#endif // ORDER_STATUS_H
