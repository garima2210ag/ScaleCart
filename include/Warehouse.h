#pragma once

#include <string>
#include <unordered_map>

struct Warehouse {
    int warehouseId;
    std::string name;
    int distance;

    std::unordered_map<int, int> stock;
};

struct Allocation {
    int warehouseId;
    std::string warehouseName;
    int quantity;
    int distance;
};
