#include "ReportGenerator.h"
#include <fstream>
#include <unordered_map>
#include <iostream>

size_t ReportGenerator::generate(const std::string& fromDate, const std::string& toDate,
                                   const std::string& outPath) {
    std::vector<Order> orders = dao_.queryOrders(fromDate, toDate);

    std::ofstream out(outPath);
    if (!out.is_open()) {
        std::cerr << "Failed to open report output file: " << outPath << "\n";
        return 0;
    }

    out << "order_id,item_id,qty,requested_by,status,created_at\n";

    std::unordered_map<int, int> qtyByItem;
    size_t fulfilledCount = 0;

    for (const auto& o : orders) {
        out << o.id << ","
            << o.itemId << ","
            << o.qty << ","
            << o.requestedBy << ","
            << orderStatusToString(o.status) << ","
            << o.createdAt << "\n";

        qtyByItem[o.itemId] += o.qty;
        if (o.status == OrderStatus::FULFILLED) fulfilledCount++;
    }

    out << "\nSummary\n";
    out << "total_orders," << orders.size() << "\n";
    out << "fulfilled_orders," << fulfilledCount << "\n";
    out << "rejected_orders," << (orders.size() - fulfilledCount) << "\n";
    out << "\nTop Items by Volume\n";
    out << "item_id,total_qty\n";
    for (const auto& [itemId, qty] : qtyByItem) {
        out << itemId << "," << qty << "\n";
    }

    out.close();
    return orders.size();
}
