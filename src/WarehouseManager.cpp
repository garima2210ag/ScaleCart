#include "WarehouseManager.h"

#include <iostream>
#include <queue>
#include <algorithm>
#include <utility>

using namespace std;

bool WarehouseManager::addWarehouse(
    const Warehouse& warehouse) {

    lock_guard<mutex> lock(warehouseMutex);

    if (warehouse.warehouseId <= 0 ||
        warehouse.name.empty() ||
        warehouse.distance < 0) {
        return false;
    }

    for (const auto& entry : warehouse.stock) {
        if (entry.first <= 0 || entry.second < 0) {
            return false;
        }
    }

    for (const auto& w : warehouses) {
        if (w.warehouseId == warehouse.warehouseId) {
            return false;
        }
    }

    warehouses.push_back(warehouse);

    return true;
}

void WarehouseManager::displayWarehouses() const {

    lock_guard<mutex> lock(warehouseMutex);

    cout << "\n===== WAREHOUSE INVENTORY =====\n";

    for (const auto& warehouse : warehouses) {

        cout << "\nWarehouse ID: "
             << warehouse.warehouseId;

        cout << "\nName: " << warehouse.name;

        cout << "\nDistance: "
             << warehouse.distance << " km\n";

        for (const auto& entry : warehouse.stock) {
            cout << "Product ID: " << entry.first
                 << " | Stock: " << entry.second
                 << endl;
        }

        cout << "---------------------------\n";
    }
}

vector<Allocation> WarehouseManager::allocateOrder(
    int productId, int quantity) {

    lock_guard<mutex> lock(warehouseMutex);

    vector<Allocation> allocations;

    if (productId <= 0 || quantity <= 0) {
        return allocations;
    }

    long long totalAvailable = 0;

    for (const auto& warehouse : warehouses) {

        auto it = warehouse.stock.find(productId);

        if (it != warehouse.stock.end()) {
            totalAvailable += it->second;
        }
    }

    // Reject before modifying any inventory.
    if (totalAvailable < quantity) {
        return allocations;
    }

    // Min-heap: distance, warehouse index.
    using Entry = pair<int, size_t>;

    priority_queue<
        Entry,
        vector<Entry>,
        greater<Entry>
    > minHeap;

    for (size_t i = 0; i < warehouses.size(); i++) {

        auto it = warehouses[i].stock.find(productId);

        if (it != warehouses[i].stock.end() &&
            it->second > 0) {

            minHeap.push({
                warehouses[i].distance, i
            });
        }
    }

    int remaining = quantity;

    vector<pair<size_t, int>> plannedUpdates;

    // Prepare the allocation plan first.
    while (remaining > 0 && !minHeap.empty()) {

        size_t index = minHeap.top().second;

        minHeap.pop();

        Warehouse& warehouse = warehouses[index];

        int available = warehouse.stock.at(productId);

        int allocated = min(available, remaining);

        allocations.push_back({
            warehouse.warehouseId,
            warehouse.name,
            allocated,
            warehouse.distance
        });

        plannedUpdates.push_back({
            index, allocated
        });

        remaining -= allocated;
    }

    if (remaining != 0) {
        return {};
    }

    // Commit only after the complete plan is ready.
    for (const auto& update : plannedUpdates) {

        warehouses[update.first]
            .stock.at(productId) -= update.second;
    }

    return allocations;
}

int WarehouseManager::getTotalStock(
    int productId) const {

    lock_guard<mutex> lock(warehouseMutex);

    long long total = 0;

    for (const auto& warehouse : warehouses) {

        auto it = warehouse.stock.find(productId);

        if (it != warehouse.stock.end()) {
            total += it->second;
        }
    }

    return static_cast<int>(total);
}