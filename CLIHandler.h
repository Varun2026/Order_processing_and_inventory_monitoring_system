#ifndef CLI_HANDLER_H
#define CLI_HANDLER_H

#include <vector>
#include <string>
#include "RBACManager.h"
#include "OrderManager.h"
#include "InventoryManager.h"
#include "ReportGenerator.h"
#include "OrderQueue.h"

// Single entry point for all commands. Every command is authenticated and
// authorized via RBACManager before it is allowed to touch any business
// class. This is what stops a caller from bypassing RBAC by calling a
// module directly.
class CLIHandler {
public:
    CLIHandler(RBACManager& rbac, OrderManager& orderManager,
               InventoryManager& inventory, ReportGenerator& report,
               OrderQueue& queue)
        : rbac_(rbac), orderManager_(orderManager), inventory_(inventory),
          report_(report), queue_(queue) {}

    // argv style: {"--user", "alice", "order", "add", "--item", "101", "--qty", "5"}
    // Returns process exit code (0 = success).
    int dispatch(const std::vector<std::string>& args);

private:
    RBACManager& rbac_;
    OrderManager& orderManager_;
    InventoryManager& inventory_;
    ReportGenerator& report_;
    OrderQueue& queue_;

    std::string getFlag(const std::vector<std::string>& args, const std::string& flag) const;

    int handleOrderAdd(const User& user, const std::vector<std::string>& args);
    int handleOrderList(const User& user, const std::vector<std::string>& args);
    int handleInventoryUpdate(const User& user, const std::vector<std::string>& args);
    int handleReportGenerate(const User& user, const std::vector<std::string>& args);
};

#endif // CLI_HANDLER_H
