#include "Simulation.h"
#include "Inventory.h"

#include <iostream>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <iomanip>

using namespace std;

void runFlashSaleSimulation() {

    Inventory inventory;

    const int initialStock = 100;
    const int totalCustomers = 1000;
    const int workerCount = 20;

    inventory.addProduct(
        Product(501, "Flash Sale Headphones",
                99900, initialStock)
    );

    atomic<int> successfulOrders{0};
    atomic<int> failedOrders{0};
    atomic<int> nextCustomer{0};

    vector<thread> workers;

    cout << "\n================================\n";
    cout << "     FLASH SALE SIMULATION\n";
    cout << "================================\n";

    cout << "Initial Stock: " << initialStock << endl;
    cout << "Total Customers: " << totalCustomers << endl;
    cout << "Worker Threads: " << workerCount << endl;

    cout << "\nProcessing concurrent orders...\n";

    auto start = chrono::steady_clock::now();

    for (int i = 0; i < workerCount; i++) {

        workers.emplace_back([&]() {

            while (true) {

                int customer = nextCustomer.fetch_add(1);

                if (customer >= totalCustomers) {
                    break;
                }

                bool success =
                    inventory.placeOrder(501, 1, false);

                if (success) {
                    successfulOrders++;
                }
                else {
                    failedOrders++;
                }
            }
        });
    }

    for (auto& worker : workers) {
        worker.join();
    }

    auto end = chrono::steady_clock::now();

    double duration =
        chrono::duration<double, milli>(
            end - start
        ).count();

    int success = successfulOrders.load();
    int failed = failedOrders.load();

    int remainingStock = inventory.getStock(501);

    int oversoldUnits =
        success > initialStock
        ? success - initialStock : 0;

    cout << "\n===== SIMULATION RESULTS =====\n";

    cout << "Total Requests: "
         << totalCustomers << endl;

    cout << "Successful Orders: "
         << success << endl;

    cout << "Rejected Orders: "
         << failed << endl;

    cout << "Remaining Stock: "
         << remainingStock << endl;

    cout << "Oversold Units: "
         << oversoldUnits << endl;

    cout << "Recorded Orders: "
         << inventory.getOrderCount() << endl;

    cout << "Execution Time: "
         << fixed << setprecision(2)
         << duration << " ms\n";

    if (duration > 0) {
        cout << "Throughput: "
             << totalCustomers * 1000.0 / duration
             << " requests/sec\n";
    }

    bool passed =
        success == initialStock &&
        failed == totalCustomers - initialStock &&
        remainingStock == 0 &&
        oversoldUnits == 0 &&
        inventory.getOrderCount() == success;

    if (passed) {
        cout << "\nTEST PASSED: Zero overselling!\n";
    }
    else {
        cout << "\nTEST FAILED!\n";
    }

    cout << "================================\n";
}