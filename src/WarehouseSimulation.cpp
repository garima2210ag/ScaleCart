#include "WarehouseSimulation.h"
#include "WarehouseManager.h"

#include <iostream>
#include <limits>

using namespace std;

void runWarehouseSimulation() {

    WarehouseManager manager;

    manager.addWarehouse({
        1,
        "Warehouse A",
        10,
        {{101, 5}, {102, 15}, {103, 20}}
    });

    manager.addWarehouse({
        2,
        "Warehouse B",
        25,
        {{101, 20}, {102, 25}, {103, 30}}
    });

    manager.addWarehouse({
        3,
        "Warehouse C",
        60,
        {{101, 50}, {102, 40}, {103, 60}}
    });

    cout << "\n================================\n";
    cout << "  MULTI-WAREHOUSE ALLOCATION\n";
    cout << "================================\n";

    manager.displayWarehouses();

    int productId, quantity;

    cout << "\nEnter Product ID: ";

    if (!(cin >> productId)) {
        if (!cin.eof()) {
            cin.clear();
            cin.ignore(
                numeric_limits<streamsize>::max(), '\n'
            );
        }
        return;
    }

    cout << "Enter Required Quantity: ";

    if (!(cin >> quantity)) {
        if (!cin.eof()) {
            cin.clear();
            cin.ignore(
                numeric_limits<streamsize>::max(), '\n'
            );
        }
        return;
    }

    int initialStock =
        manager.getTotalStock(productId);

    auto allocations =
        manager.allocateOrder(productId, quantity);

    if (allocations.empty()) {

        cout << "\nORDER REJECTED!\n";
        cout << "Invalid request or insufficient stock.\n";

        cout << "Available Stock: "
             << initialStock << endl;

        cout << "Remaining Stock: "
             << manager.getTotalStock(productId)
             << endl;

        return;
    }

    cout << "\n===== OPTIMIZED ALLOCATION =====\n";

    int totalAllocated = 0;

    long long deliveryCostScore = 0;

    for (const auto& allocation : allocations) {

        cout << "\nWarehouse: "
             << allocation.warehouseName;

        cout << "\nAllocated Quantity: "
             << allocation.quantity;

        cout << "\nDistance: "
             << allocation.distance << " km\n";

        cout << "---------------------------\n";

        totalAllocated += allocation.quantity;

        deliveryCostScore +=
            1LL * allocation.quantity
            * allocation.distance;
    }

    cout << "\n===== ALLOCATION SUMMARY =====\n";

    cout << "Requested Quantity: "
         << quantity << endl;

    cout << "Total Allocated: "
         << totalAllocated << endl;

    cout << "Warehouses Used: "
         << allocations.size() << endl;

    cout << "Delivery Cost Score: "
         << deliveryCostScore << " unit-km\n";

    cout << "Initial Stock: "
         << initialStock << endl;

    cout << "Remaining Stock: "
         << manager.getTotalStock(productId)
         << endl;

    if (totalAllocated == quantity &&
        manager.getTotalStock(productId) ==
        initialStock - quantity) {

        cout << "\nTEST PASSED: Allocation successful!\n";
    }
    else {
        cout << "\nTEST FAILED!\n";
    }

    manager.displayWarehouses();
}
