// Compare normalized inventories; no network activity or target interaction.
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using Key = std::pair<std::string, int>;
using Inventory = std::map<Key, std::string>;
static Inventory load(const char *path) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("cannot open inventory");
    std::string line;
    if (!std::getline(f, line) || line != "protocol,port,state,service,product,version")
        throw std::runtime_error("invalid CSV header; use nmap_inventory.py");
    Inventory result;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        std::istringstream input(line);
        std::vector<std::string> fields;
        std::string field;
        while (std::getline(input, field, ',')) fields.push_back(field);
        if (line.back() == ',') fields.emplace_back();
        if (fields.size() != 6 || fields[2] != "open" ||
            (fields[0] != "tcp" && fields[0] != "udp" && fields[0] != "sctp"))
            throw std::runtime_error("invalid row");
        std::size_t consumed = 0;
        int port = std::stoi(fields[1], &consumed);
        if (consumed != fields[1].size() || port < 1 || port > 65535)
            throw std::runtime_error("invalid port");
        auto value = fields[3] + "," + fields[4] + "," + fields[5];
        if (!result.emplace(Key{fields[0], port}, value).second)
            throw std::runtime_error("duplicate port");
    }
    return result;
}
int main(int argc, char **argv) {
    if (argc != 3) { std::cerr << "Usage: inventory_diff BEFORE.csv AFTER.csv\n"; return 2; }
    try {
        auto before = load(argv[1]), after = load(argv[2]);
        unsigned added = 0, removed = 0, changed = 0, unchanged = 0;
        for (const auto &[key, value] : before) {
            auto it = after.find(key);
            if (it == after.end()) { ++removed; std::cout << "REMOVED " << key.first << '/' << key.second << ' ' << value << '\n'; }
            else if (it->second != value) { ++changed; std::cout << "CHANGED " << key.first << '/' << key.second << ' ' << value << " -> " << it->second << '\n'; }
            else ++unchanged;
        }
        for (const auto &[key, value] : after) if (!before.count(key)) {
            ++added; std::cout << "ADDED " << key.first << '/' << key.second << ' ' << value << '\n';
        }
        std::cout << "Summary: added=" << added << " removed=" << removed << " changed=" << changed << " unchanged=" << unchanged << '\n';
    } catch (const std::exception &e) { std::cerr << "inventory_diff: " << e.what() << '\n'; return 1; }
}
