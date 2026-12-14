#include "WarehouseManager.h"

#include <iostream>
#include <stdexcept>
#include <thread>
#include <atomic>
#include <vector>

using namespace std;

void check(bool condition, const char* message) {
    if (!condition) {
        throw runtime_error(message);
    }

    cout << "[PASS] " << message << endl;
}

void setupWarehouses(WarehouseManager& manager) {
    manager.addWarehouse({
        1, "Warehouse A", 10, {{101, 5}}
    });

    manager.addWarehouse({
        2, "Warehouse B", 25, {{101, 20}}
    });

    manager.addWarehouse({
        3, "Warehouse C", 60, {{101, 50}}
    });
}

int main() {
    try {
        WarehouseManager manager;

        setupWarehouses(manager);

        // Test 1: Initial inventory
        check(
            manager.getTotalStock(101) == 75,
            "Correct initial warehouse stock"
        );

        // Test 2: Duplicate warehouse
        check(
            !manager.addWarehouse({
                1, "Duplicate", 10, {{101, 10}}
            }),
            "Reject duplicate warehouse ID"
        );

        // Test 3: Invalid warehouse distance
        check(
            !manager.addWarehouse({
                4, "Invalid", -10, {{101, 10}}
            }),
            "Reject negative warehouse distance"
        );

        // Test 4: Invalid warehouse stock
        check(
            !manager.addWarehouse({
                4, "Invalid", 10, {{101, -5}}
            }),
            "Reject negative warehouse stock"
        );

        // Test 5: Allocate across warehouses
        auto allocations = manager.allocateOrder(101, 10);

        check(
            allocations.size() == 2,
            "Split order across two warehouses"
        );

        // Test 6: Verify nearest-first allocation
        check(
            allocations[0].warehouseId == 1 &&
            allocations[0].quantity == 5 &&
            allocations[1].warehouseId == 2 &&
            allocations[1].quantity == 5,
            "Greedy nearest-first allocation"
        );

        // Test 7: Verify delivery cost
        long long cost = 0;

        for (const auto& allocation : allocations) {
            cost += 1LL * allocation.quantity
                    * allocation.distance;
        }

        check(
            cost == 175,
            "Correct optimized delivery cost"
        );

        // Test 8: Verify remaining inventory
        check(
            manager.getTotalStock(101) == 65,
            "Correct remaining warehouse stock"
        );

        // Test 9: Insufficient inventory
        check(
            manager.allocateOrder(101, 100).empty(),
            "Reject insufficient inventory"
        );

        // Test 10: Atomic rejection
        check(
            manager.getTotalStock(101) == 65,
            "Rejected order preserves all stock"
        );

        // Test 11: Negative quantity
        check(
            manager.allocateOrder(101, -5).empty(),
            "Reject negative quantity"
        );

        // Test 12: Zero quantity
        check(
            manager.allocateOrder(101, 0).empty(),
            "Reject zero quantity"
        );

        // Test 13: Invalid product
        check(
            manager.allocateOrder(999, 5).empty(),
            "Reject nonexistent product"
        );

        // Test 14: Allocate all remaining stock
        auto finalAllocation =
            manager.allocateOrder(101, 65);

        int totalAllocated = 0;

        for (const auto& allocation : finalAllocation) {
            totalAllocated += allocation.quantity;
        }

        check(
            totalAllocated == 65 &&
            manager.getTotalStock(101) == 0,
            "Allocate entire remaining inventory"
        );

        // Test 15: Concurrent warehouse allocation
        WarehouseManager concurrentManager;

        setupWarehouses(concurrentManager);

        atomic<int> successfulOrders{0};
        atomic<int> rejectedOrders{0};
        atomic<int> allocatedUnits{0};
        atomic<int> invalidAllocations{0};

        vector<thread> workers;

        for (int i = 0; i < 20; i++) {
            workers.emplace_back([&]() {

                for (int j = 0; j < 50; j++) {

                    auto result =
                        concurrentManager.allocateOrder(
                            101, 2
                        );

                    if (!result.empty()) {
                        successfulOrders++;

                        int units = 0;

                        for (const auto& allocation : result) {
                            units += allocation.quantity;
                        }

                        allocatedUnits += units;

                        if (units != 2) {
                            invalidAllocations++;
                        }
                    }
                    else {
                        rejectedOrders++;
                    }
                }
            });
        }

        for (auto& worker : workers) {
            worker.join();
        }

        check(
            successfulOrders.load() == 37 &&
            rejectedOrders.load() == 963 &&
            allocatedUnits.load() == 74 &&
            invalidAllocations.load() == 0 &&
            concurrentManager.getTotalStock(101) == 1,
            "Concurrent allocation: no overselling or partial orders"
        );

        cout << "\nALL WAREHOUSE TESTS PASSED!\n";

        return 0;
    }
    catch (const exception& e) {
        cerr << "\nTEST FAILED: " << e.what() << endl;

        return 1;
    }
}
