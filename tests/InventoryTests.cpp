#include "Inventory.h"

#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>
#include <atomic>

using namespace std;

void check(bool condition, const char* message) {
    if (!condition) {
        throw runtime_error(message);
    }

    cout << "[PASS] " << message << endl;
}

int main() {
    try {
        Inventory inventory;

        // Test 1: Add product
        check(
            inventory.addProduct(
                Product(101, "Headphones", 199900, 100)
            ),
            "Add product"
        );

        // Test 2: Reject duplicate product
        check(
            !inventory.addProduct(
                Product(101, "Duplicate", 50000, 10)
            ),
            "Reject duplicate product ID"
        );

        // Test 3: Search existing product
        auto product = inventory.searchProduct(101);

        check(
            product.has_value(),
            "Search existing product"
        );

        // Test 4: Search nonexistent product
        check(
            !inventory.searchProduct(999).has_value(),
            "Search nonexistent product"
        );

        // Test 5: Place valid order
        check(
            inventory.placeOrder(101, 5, false),
            "Place valid order"
        );

        // Test 6: Verify stock deduction
        check(
            inventory.getStock(101) == 95,
            "Correct stock deduction"
        );

        // Test 7: Insufficient stock
        check(
            !inventory.placeOrder(101, 100, false),
            "Reject insufficient stock order"
        );

        // Test 8: Negative quantity
        check(
            !inventory.placeOrder(101, -5, false),
            "Reject negative quantity"
        );

        // Test 9: Zero quantity
        check(
            !inventory.placeOrder(101, 0, false),
            "Reject zero quantity"
        );

        // Test 10: Invalid product ID
        check(
            !inventory.placeOrder(999, 5, false),
            "Reject invalid product ID"
        );

        // Test 11: Failed orders do not change stock
        check(
            inventory.getStock(101) == 95,
            "Failed orders preserve inventory"
        );

        // Test 12: Verify order history count
        check(
            inventory.getOrderCount() == 1,
            "Correct order history count"
        );

        // Test 13: Exact stock purchase
        check(
            inventory.placeOrder(101, 95, false),
            "Purchase entire remaining stock"
        );

        // Test 14: Stock reaches zero
        check(
            inventory.getStock(101) == 0,
            "Stock reaches zero correctly"
        );

        // Test 15: Reject sold-out product
        check(
            !inventory.placeOrder(101, 1, false),
            "Reject sold-out product"
        );

        // Test 16: Concurrent order processing
        Inventory concurrentInventory;

        concurrentInventory.addProduct(
            Product(501, "Flash Sale Product", 99900, 100)
        );

        atomic<int> successfulOrders{0};
        atomic<int> rejectedOrders{0};

        vector<thread> workers;

        for (int i = 0; i < 20; i++) {
            workers.emplace_back([&]() {
                for (int j = 0; j < 50; j++) {
                    if (concurrentInventory.placeOrder(
                            501, 1, false)) {
                        successfulOrders++;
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
            successfulOrders.load() == 100 &&
            rejectedOrders.load() == 900 &&
            concurrentInventory.getStock(501) == 0 &&
            concurrentInventory.getOrderCount() == 100,
            "Concurrent orders: zero overselling"
        );

        cout << "\nALL INVENTORY TESTS PASSED!\n";

        return 0;
    }
    catch (const exception& e) {
        cerr << "\nTEST FAILED: " << e.what() << endl;

        return 1;
    }
}
