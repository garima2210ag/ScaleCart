
#include "DatabaseManager.h"

#include <iostream>
#include <future>
#include <chrono>
#include <stdexcept>
#include <memory>
#include <string>
#include <unordered_map>
#include <limits>
#include <utility>

using namespace std;

int passedTests = 0;

void check(bool condition, const string& message) {
    if (!condition) {
        throw runtime_error(message);
    }

    passedTests++;
    cout << "[PASS] " << message << "\n";
}

template <typename T>
T waitForResult(future<T>& result) {
    if (result.wait_for(chrono::seconds(15))
        != future_status::ready) {

        throw runtime_error("Async query timed out");
    }

    return result.get();
}

vector<DatabaseProduct> fetchProducts(
    DatabaseManager& database
) {
    auto promise = make_shared<
        std::promise<vector<DatabaseProduct>>
    >();

    auto future = promise->get_future();

    database.getAllProductsAsync(
        [promise](auto products) {
            promise->set_value(move(products));
        },
        [promise](exception_ptr error) {
            promise->set_exception(error);
        }
    );

    return waitForResult(future);
}

optional<DatabaseProduct> fetchProduct(
    DatabaseManager& database,
    int id
) {
    auto promise = make_shared<
        std::promise<optional<DatabaseProduct>>
    >();

    auto future = promise->get_future();

    database.getProductByIdAsync(
        id,
        [promise](auto product) {
            promise->set_value(move(product));
        },
        [promise](exception_ptr error) {
            promise->set_exception(error);
        }
    );

    return waitForResult(future);
}

long long fetchStock(
    DatabaseManager& database,
    int id
) {
    auto promise = make_shared<std::promise<long long>>();
    auto future = promise->get_future();

    database.getWarehouseStockAsync(
        id,
        [promise](long long stock) {
            promise->set_value(stock);
        },
        [promise](exception_ptr error) {
            promise->set_exception(error);
        }
    );

    return waitForResult(future);
}

bool sameProduct(
    const DatabaseProduct& first,
    const DatabaseProduct& second
) {
    return first.id == second.id &&
           first.name == second.name &&
           first.priceInPaise == second.priceInPaise &&
           first.quantity == second.quantity;
}

int main() {
    cout << "================================\n";
    cout << " SCALECART ASYNC DATABASE TESTS\n";
    cout << "================================\n\n";

    try {
        DatabaseManager database(4);

        auto syncProducts = database.getAllProducts();
        auto asyncProducts = fetchProducts(database);

        // Test 1: Async retrieval
        check(
            !asyncProducts.empty(),
            "Async product retrieval successful"
        );

        // Test 2: Product count consistency
        check(
            syncProducts.size() == asyncProducts.size(),
            "Sync and async product counts match"
        );

        unordered_map<int, DatabaseProduct> syncIndex;

        for (const auto& product : syncProducts) {
            syncIndex.emplace(product.id, product);
        }

        bool productsMatch = true;
        bool lookupsMatch = true;
        bool stockMatches = true;

        unordered_map<int, int> asyncIds;

        for (const auto& product : asyncProducts) {
            if (++asyncIds[product.id] != 1) {
                productsMatch = false;
            }

            auto it = syncIndex.find(product.id);

            if (it == syncIndex.end() ||
                !sameProduct(it->second, product)) {

                productsMatch = false;
            }

            auto fetched = fetchProduct(database, product.id);

            if (!fetched || !sameProduct(*fetched, product)) {
                lookupsMatch = false;
            }

            if (fetchStock(database, product.id)
                != product.quantity) {

                stockMatches = false;
            }
        }

        // Test 3: Sync/async data consistency
        check(
            productsMatch,
            "Sync and async product records match"
        );

        // Test 4: Async individual lookups
        check(
            lookupsMatch,
            "Async individual product lookups are consistent"
        );

        // Test 5: Async warehouse stock
        check(
            stockMatches,
            "Async warehouse stock matches product inventory"
        );

        int missingId = numeric_limits<int>::max();

        while (missingId > 0 &&
               syncIndex.count(missingId) != 0) {
            missingId--;
        }

        if (missingId <= 0) {
            throw runtime_error("No unused product ID found");
        }

        // Test 6: Missing product
        check(
            !fetchProduct(database, missingId).has_value(),
            "Async nonexistent product handling"
        );

        // Test 7: Negative product ID
        check(
            !fetchProduct(database, -1).has_value(),
            "Async negative product ID handling"
        );

        // Test 8: Zero product ID
        check(
            !fetchProduct(database, 0).has_value(),
            "Async zero product ID handling"
        );

        // Test 9: Missing product stock
        check(
            fetchStock(database, missingId) == 0,
            "Async nonexistent product stock is zero"
        );

        // Test 10: Concurrent asynchronous queries
        vector<future<optional<DatabaseProduct>>> pending;

        const auto reference = asyncProducts.front();

        constexpr int queryCount = 20;

        for (int i = 0; i < queryCount; i++) {
            auto promise = make_shared<
                std::promise<optional<DatabaseProduct>>
            >();

            pending.push_back(promise->get_future());

            database.getProductByIdAsync(
                reference.id,
                [promise](auto product) {
                    promise->set_value(move(product));
                },
                [promise](exception_ptr error) {
                    promise->set_exception(error);
                }
            );
        }

        bool concurrentResultsMatch = true;

        for (auto& result : pending) {
            auto product = waitForResult(result);

            if (!product ||
                !sameProduct(*product, reference)) {

                concurrentResultsMatch = false;
            }
        }

        check(
            concurrentResultsMatch,
            "All 20 concurrent async queries returned correct data"
        );

        cout << "\n================================\n";
        cout << "Products verified: " << asyncProducts.size() << "\n";
        cout << "Concurrent async queries: " << queryCount << "\n";
        cout << "Tests passed: " << passedTests << "/10\n";
        cout << "ALL ASYNC DATABASE TESTS PASSED\n";
        cout << "================================\n";

        return 0;

    } catch (const exception& error) {
        cerr << "\nASYNC DATABASE TEST FAILED\n";
        cerr << "Reason: " << error.what() << "\n";
        cerr << "Checks passed before failure: "
             << passedTests << "/10\n";

        return 1;
    }
}
