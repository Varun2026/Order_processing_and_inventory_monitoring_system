#include "RBACManager.h"

std::string actionToString(Action action) {
    switch (action) {
        case Action::ADD_ORDER:         return "ADD_ORDER";
        case Action::LIST_ORDERS:       return "LIST_ORDERS";
        case Action::UPDATE_INVENTORY:  return "UPDATE_INVENTORY";
        case Action::MANAGE_USERS:      return "MANAGE_USERS";
        case Action::MANAGE_SCHEMA:     return "MANAGE_SCHEMA";
        case Action::GENERATE_REPORT:   return "GENERATE_REPORT";
        case Action::VIEW_AUDIT_LOG:    return "VIEW_AUDIT_LOG";
    }
    return "UNKNOWN_ACTION";
}

std::optional<User> RBACManager::authenticate(const std::string& username) {
    return dao_.findUserByUsername(username);
}

bool RBACManager::isPermitted(Role role, Action action) const {
    switch (role) {
        case Role::ORDER_MANAGER:
            return action == Action::ADD_ORDER || action == Action::LIST_ORDERS;

        case Role::DB_ADMIN:
            return action == Action::UPDATE_INVENTORY ||
                   action == Action::MANAGE_USERS ||
                   action == Action::MANAGE_SCHEMA;

        case Role::BACKEND_MANAGER:
            return action == Action::GENERATE_REPORT || action == Action::VIEW_AUDIT_LOG;

        default:
            return false;
    }
}

bool RBACManager::authorize(const User& user, Action action) {
    bool permitted = user.authenticated && isPermitted(user.role, action);

    dao_.writeAuditLog(user.username, actionToString(action),
                        permitted ? "ALLOWED" : "DENIED");

    return permitted;
}
