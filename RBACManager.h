#ifndef RBAC_MANAGER_H
#define RBAC_MANAGER_H

#include <string>
#include <optional>
#include "User.h"
#include "DatabaseDAO.h"

// Actions that a role may or may not be permitted to perform.
// Every CLI command maps to exactly one of these before it is allowed to run.
enum class Action {
    ADD_ORDER,
    LIST_ORDERS,
    UPDATE_INVENTORY,
    MANAGE_USERS,
    MANAGE_SCHEMA,
    GENERATE_REPORT,
    VIEW_AUDIT_LOG
};

std::string actionToString(Action action);

// Enforces role-based access control at the DAO boundary so that no code
// path (CLI, tests, future API layer) can reach the database without an
// authorization check.
class RBACManager {
public:
    explicit RBACManager(DatabaseDAO& dao) : dao_(dao) {}

    // Looks up the user and, for this training/demo build, treats a
    // successful lookup as authentication (swap in password hashing for
    // production use).
    std::optional<User> authenticate(const std::string& username);

    // Returns true if the given role is permitted to perform the action.
    // Logs every denied attempt to the audit log via the DAO.
    bool authorize(const User& user, Action action);

private:
    DatabaseDAO& dao_;
    bool isPermitted(Role role, Action action) const;
};

#endif // RBAC_MANAGER_H
