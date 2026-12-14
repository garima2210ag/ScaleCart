
#pragma once

#include "Warehouse.h"
#include <vector>
#include <mutex>

class WarehouseManager {

private:

    std::vector<Warehouse> warehouses;

    mutable std::mutex warehouseMutex;

public:

    bool addWarehouse(const Warehouse& warehouse);

    void displayWarehouses() const;

    std::vector<Allocation> allocateOrder(
        int productId,
        int quantity
    );

    int getTotalStock(int productId) const;

    // Retrieve a thread-safe snapshot of all warehouses
    std::vector<Warehouse> getAllWarehouses() const;
};
