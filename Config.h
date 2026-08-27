#ifndef CONFIG_H
#define CONFIG_H

#include <string>
#include <unordered_map>
#include <fstream>
#include <sstream>

// Minimal INI-style key=value config reader (no external dependency).
// Lines starting with '#' or ';' are treated as comments.
class Config {
public:
    static Config load(const std::string& path) {
        Config cfg;
        std::ifstream file(path);
        std::string line;
        while (std::getline(file, line)) {
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;
            auto pos = line.find('=');
            if (pos == std::string::npos) continue;
            std::string key = line.substr(0, pos);
            std::string value = line.substr(pos + 1);
            cfg.values_[key] = value;
        }
        return cfg;
    }

    std::string get(const std::string& key, const std::string& fallback = "") const {
        auto it = values_.find(key);
        return it != values_.end() ? it->second : fallback;
    }

    int getInt(const std::string& key, int fallback = 0) const {
        auto it = values_.find(key);
        if (it == values_.end()) return fallback;
        try { return std::stoi(it->second); } catch (...) { return fallback; }
    }

private:
    std::unordered_map<std::string, std::string> values_;
};

#endif // CONFIG_H
