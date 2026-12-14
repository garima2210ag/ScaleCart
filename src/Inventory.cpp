#include "Inventory.h"
#include <iostream>
#include <iomanip>
#include <limits>

using namespace std;

bool Inventory::addProduct(const Product& product) {
    lock_guard<mutex> lock(inventoryMutex);

    return products.emplace(
        product.getId(), product
    ).second;
}

void Inventory::displayProducts() const {
    lock_guard<mutex> lock(inventoryMutex);

    cout << "\n===== Available Products =====\n";

    for (const auto& entry : products) {
        const Product& p = entry.second;

        cout << "\nProduct ID: " << p.getId();
        cout << "\nName: " << p.getName();
        cout << "\nPrice: Rs. " << fixed
             << setprecision(2)
             << p.getPrice() / 100.0;
        cout << "\nStock: " << p.getQuantity();
        cout << "\n---------------------------\n";
    }
}

optional<Product> Inventory::searchProduct(int id) const {
    lock_guard<mutex> lock(inventoryMutex);

    auto it = products.find(id);

    if (it == products.end()) {
        return nullopt;
    }

    return it->second;
}

bool Inventory::placeOrder(int id, int quantity,
                           bool verbose) {

    lock_guard<mutex> lock(inventoryMutex);

    auto it = products.find(id);

    if (it == products.end()) {
        if (verbose)
            cout << "Product not found!\n";

        return false;
    }

    Product& product = it->second;

    if (quantity <= 0 ||
        quantity > product.getQuantity()) {

        if (verbose)
            cout << "Invalid quantity or insufficient stock!\n";

        return false;
    }

    if (product.getPrice() >
        numeric_limits<long long>::max() / quantity) {

        if (verbose)
            cout << "Order amount is too large!\n";

        return false;
    }

    Order order;

    order.orderId = nextOrderId;
    order.productId = id;
    order.productName = product.getName();
    order.quantity = quantity;
    order.totalAmount = product.getPrice() * quantity;
    order.status = "CONFIRMED";

    orders.push_back(order);

    product.reduceStock(quantity);

    nextOrderId++;

    if (verbose) {
        cout << "\nOrder placed successfully!\n";
        cout << "Order ID: " << order.orderId << endl;
        cout << "Product: " << order.productName << endl;
        cout << "Total Amount: Rs. " << fixed
             << setprecision(2)
             << order.totalAmount / 100.0 << endl;
        cout << "Remaining Stock: "
             << product.getQuantity() << endl;
    }

    return true;
}

void Inventory::displayOrders() const {
    lock_guard<mutex> lock(inventoryMutex);

    cout << "\n===== Order History =====\n";

    if (orders.empty()) {
        cout << "No orders found!\n";
        return;
    }

    for (const auto& order : orders) {
        cout << "\nOrder ID: " << order.orderId;
        cout << "\nProduct: " << order.productName;
        cout << "\nQuantity: " << order.quantity;
        cout << "\nTotal: Rs. " << fixed
             << setprecision(2)
             << order.totalAmount / 100.0;
        cout << "\nStatus: " << order.status;
        cout << "\n---------------------------\n";
    }
}

int Inventory::getStock(int id) const {
    lock_guard<mutex> lock(inventoryMutex);

    auto it = products.find(id);

    if (it == products.end()) {
        return -1;
    }

    return it->second.getQuantity();
}

int Inventory::getOrderCount() const {
    lock_guard<mutex> lock(inventoryMutex);

    return static_cast<int>(orders.size());
}