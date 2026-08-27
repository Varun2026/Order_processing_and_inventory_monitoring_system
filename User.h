#ifndef USER_H
#define USER_H

#include <string>

enum class Role {
    DB_ADMIN,
    ORDER_MANAGER,
    BACKEND_MANAGER,
    UNKNOWN
};

inline std::string roleToString(Role role) {
    switch (role) {
        case Role::DB_ADMIN:        return "DB_ADMIN";
        case Role::ORDER_MANAGER:   return "ORDER_MANAGER";
        case Role::BACKEND_MANAGER: return "BACKEND_MANAGER";
        default:                    return "UNKNOWN";
    }
}

inline Role roleFromString(const std::string& s) {
    if (s == "DB_ADMIN")        return Role::DB_ADMIN;
    if (s == "ORDER_MANAGER")   return Role::ORDER_MANAGER;
    if (s == "BACKEND_MANAGER") return Role::BACKEND_MANAGER;
    return Role::UNKNOWN;
}

struct User {
    long long id = -1;
    std::string username;
    Role role = Role::UNKNOWN;
    bool authenticated = false;
};

#endif // USER_H
