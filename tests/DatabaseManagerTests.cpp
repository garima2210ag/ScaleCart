
#include "DatabaseManager.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <future>
#include <chrono>
#include <memory>
#include <limits>

using namespace std;

int passedTests = 0;

void check(bool condition, const string& message) {
    if (!condition) {
        throw runtime_error(message);
    }

    passedTests++;
    cout << "[PASS] " << message << "\n";
}

long long fetchWarehouseStock(
    DatabaseManager& database,
    int productId
) {
    auto promise = make_shared<std::promise<long long>>();
    auto future = promise->get_future();

    database.getWarehouseStockAsync(
        productId,
        [promise](long long stock) {
            promise->set_value(stock);
        },
        [promise](exception_ptr error) {
            promise->set_exception(error);
        }
    );

    if (future.wait_for(chrono::seconds(15))
        != future_status::ready) {
        throw runtime_error("Warehouse stock query timed out");
    }

    return future.get();
}

int main() {
    cout << "================================\n";
    cout << " SCALECART DATABASE TESTS\n";
    cout << "================================\n\n";

    try {
        DatabaseManager database(4);

        // Test 1: Database connectivity
        check(
            database.testConnection(),
            "Database connection successful"
        );

        auto products = database.getAllProducts();

        // Test 2: Product retrieval
        check(
            !products.empty(),
            "Product inventory retrieved successfully"
        );

        unordered_set<int> productIds;

        bool validIds = true;
        bool uniqueIds = true;
        bool validNames = true;
        bool validPrices = true;
        bool validStock = true;

        for (const auto& product : products) {
            if (product.id <= 0) {
                validIds = false;
            }

            if (!productIds.insert(product.id).second) {
                uniqueIds = false;
            }

            if (product.name.empty()) {
                validNames = false;
            }

            if (product.priceInPaise < 0) {
                validPrices = false;
            }

            if (product.quantity < 0) {
                validStock = false;
            }
        }

        // Tests 3-7: Product integrity
        check(validIds, "All product IDs are valid");
        check(uniqueIds, "All product IDs are unique");
        check(validNames, "All product names are valid");
        check(validPrices, "All product prices are non-negative");
        check(validStock, "All stock quantities are non-negative");

        bool lookupConsistent = true;
        bool warehouseConsistent = true;

        long long totalProductStock = 0;
        long long totalWarehouseStock = 0;

        cout << "\n===== DATABASE INVENTORY =====\n";

        for (const auto& product : products) {
            auto fetched = database.getProductById(product.id);

            if (!fetched ||
                fetched->id != product.id ||
                fetched->name != product.name ||
                fetched->priceInPaise != product.priceInPaise ||
                fetched->quantity != product.quantity) {

                lookupConsistent = false;
            }

            long long warehouseStock =
                fetchWarehouseStock(database, product.id);

            if (warehouseStock != product.quantity) {
                warehouseConsistent = false;
            }

            totalProductStock += product.quantity;
            totalWarehouseStock += warehouseStock;

            cout << "ID: " << product.id
                 << " | Name: " << product.name
                 << " | Stock: " << product.quantity
                 << "\n";
        }

        cout << "\n";

        // Test 8: Product lookup consistency
        check(
            lookupConsistent,
            "Individual product lookups match product listing"
        );

        // Test 9: Warehouse inventory consistency
        check(
            warehouseConsistent,
            "Product stock matches warehouse stock"
        );

        // Test 10: Aggregate inventory consistency
        check(
            totalProductStock == totalWarehouseStock,
            "Aggregate inventory is consistent"
        );

        // Find an unused positive product ID.
        int missingId = numeric_limits<int>::max();

        while (missingId > 0 &&
               productIds.count(missingId) != 0) {
            missingId--;
        }

        if (missingId <= 0) {
            throw runtime_error("No unused product ID found");
        }

        // Test 11: Nonexistent product
        check(
            !database.getProductById(missingId).has_value(),
            "Nonexistent product handled correctly"
        );

        // Test 12: Negative product ID
        check(
            !database.getProductById(-1).has_value(),
            "Negative product ID handled correctly"
        );

        // Test 13: Zero product ID
        check(
            !database.getProductById(0).has_value(),
            "Zero product ID handled correctly"
        );

        // Test 14: Nonexistent product stock
        check(
            fetchWarehouseStock(database, missingId) == 0,
            "Nonexistent product has zero warehouse stock"
        );

        cout << "\n================================\n";
        cout << "Products verified: " << products.size() << "\n";
        cout << "Total inventory: " << totalProductStock << "\n";
        cout << "Tests passed: " << passedTests << "/14\n";
        cout << "ALL DATABASE TESTS PASSED\n";
        cout << "================================\n";

        return 0;

    } catch (const exception& error) {
        cerr << "\nDATABASE TEST FAILED\n";
        cerr << "Reason: " << error.what() << "\n";
        cerr << "Checks passed before failure: "
             << passedTests << "/14\n";

        return 1;
    }
}
