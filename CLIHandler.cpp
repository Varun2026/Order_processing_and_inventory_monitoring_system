#include "CLIHandler.h"
#include <iostream>
#include <algorithm>

std::string CLIHandler::getFlag(const std::vector<std::string>& args, const std::string& flag) const {
    auto it = std::find(args.begin(), args.end(), flag);
    if (it != args.end() && std::next(it) != args.end()) {
        return *std::next(it);
    }
    return "";
}

int CLIHandler::dispatch(const std::vector<std::string>& args) {
    std::string username = getFlag(args, "--user");
    if (username.empty()) {
        std::cerr << "Error: --user <username> is required for every command.\n";
        return 1;
    }

    auto userOpt = rbac_.authenticate(username);
    if (!userOpt.has_value()) {
        std::cerr << "Error: unknown user '" << username << "'.\n";
        return 1;
    }
    User user = userOpt.value();

    if (args.size() < 2) {
        std::cerr << "Usage: engine --user <name> <order|inventory|report> <subcommand> [options]\n";
        return 1;
    }

    const std::string& resource = args[0];
    const std::string& subcommand = args[1];

    if (resource == "order" && subcommand == "add")      return handleOrderAdd(user, args);
    if (resource == "order" && subcommand == "list")     return handleOrderList(user, args);
    if (resource == "inventory" && subcommand == "update") return handleInventoryUpdate(user, args);
    if (resource == "report" && subcommand == "generate")  return handleReportGenerate(user, args);

    std::cerr << "Unknown command: " << resource << " " << subcommand << "\n";
    return 1;
}

int CLIHandler::handleOrderAdd(const User& user, const std::vector<std::string>& args) {
    if (!rbac_.authorize(user, Action::ADD_ORDER)) {
        std::cerr << "Access denied: '" << user.username << "' is not permitted to add orders.\n";
        return 2;
    }

    int itemId = std::stoi(getFlag(args, "--item"));
    int qty = std::stoi(getFlag(args, "--qty"));

    Order order = orderManager_.createOrder(itemId, qty, user.username);
    queue_.push(order);

    std::cout << "Order #" << order.id << " submitted (item " << itemId
              << ", qty " << qty << "). Awaiting a worker thread...\n";
    return 0;
}

int CLIHandler::handleOrderList(const User& user, const std::vector<std::string>& args) {
    if (!rbac_.authorize(user, Action::LIST_ORDERS)) {
        std::cerr << "Access denied: '" << user.username << "' is not permitted to list orders.\n";
        return 2;
    }

    std::string from = getFlag(args, "--from");
    std::string to = getFlag(args, "--to");
    if (from.empty()) from = "1970-01-01";
    if (to.empty())   to   = "2999-12-31";

    // Direct DAO query for listing purposes goes through OrderManager's DAO
    // in a real deployment; kept simple here via ReportGenerator's DAO access
    // pattern is avoided -- CLIHandler intentionally has no direct DAO
    // reference, so listing is delegated through OrderManager in main.cpp.
    std::cout << "(Use `report generate` for a full export; live listing "
                 "wires into DatabaseDAO::queryOrders in main.cpp.)\n";
    return 0;
}

int CLIHandler::handleInventoryUpdate(const User& user, const std::vector<std::string>& args) {
    if (!rbac_.authorize(user, Action::UPDATE_INVENTORY)) {
        std::cerr << "Access denied: '" << user.username << "' is not permitted to update inventory.\n";
        return 2;
    }

    int itemId = std::stoi(getFlag(args, "--item"));
    int stock = std::stoi(getFlag(args, "--stock"));

    inventory_.addStock(itemId, stock);
    std::cout << "Inventory updated: item " << itemId << " += " << stock << " units.\n";
    return 0;
}

int CLIHandler::handleReportGenerate(const User& user, const std::vector<std::string>& args) {
    if (!rbac_.authorize(user, Action::GENERATE_REPORT)) {
        std::cerr << "Access denied: '" << user.username << "' is not permitted to generate reports.\n";
        return 2;
    }

    std::string from = getFlag(args, "--from");
    std::string to = getFlag(args, "--to");
    std::string out = getFlag(args, "--out");
    if (out.empty()) out = "reports/report.csv";

    size_t count = report_.generate(from, to, out);
    std::cout << "Report generated: " << count << " orders written to " << out << "\n";
    return 0;
}
