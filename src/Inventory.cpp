
#include "Inventory.h"
#include <iostream>
#include <iomanip>
#include <limits>

using namespace std;

// Add a new product
bool Inventory::addProduct(const Product& product) {
    lock_guard<mutex> lock(inventoryMutex);

    return products.emplace(
        product.getId(), product
    ).second;
}

// Display all products
void Inventory::displayProducts() const {
    lock_guard<mutex> lock(inventoryMutex);

    cout << "\n===== Available Products =====\n";

    for (const auto& entry : products) {
        const Product& p = entry.second;

        cout << "\nProduct ID: " << p.getId();
        cout << "\nName: " << p.getName();

        cout << "\nPrice: Rs. "
             << fixed << setprecision(2)
             << p.getPrice() / 100.0;

        cout << "\nStock: " << p.getQuantity();
        cout << "\n---------------------------\n";
    }
}

// Search for a product
optional<Product> Inventory::searchProduct(int id) const {
    lock_guard<mutex> lock(inventoryMutex);

    auto it = products.find(id);

    if (it == products.end()) {
        return nullopt;
    }

    return it->second;
}

// Core thread-safe order processing
OrderResult Inventory::createOrder(int id, int quantity) {
    lock_guard<mutex> lock(inventoryMutex);

    // Validate quantity
    if (quantity <= 0) {
        return {
            OrderError::InvalidQuantity,
            nullopt,
            -1
        };
    }

    // Check whether product exists
    auto it = products.find(id);

    if (it == products.end()) {
        return {
            OrderError::ProductNotFound,
            nullopt,
            -1
        };
    }

    Product& product = it->second;

    // Check available stock
    if (quantity > product.getQuantity()) {
        return {
            OrderError::InsufficientStock,
            nullopt,
            product.getQuantity()
        };
    }

    // Prevent integer overflow
    if (product.getPrice() >
        numeric_limits<long long>::max() / quantity) {

        return {
            OrderError::AmountOverflow,
            nullopt,
            product.getQuantity()
        };
    }

    // Prevent order ID overflow
    if (nextOrderId == numeric_limits<int>::max()) {
        return {
            OrderError::OrderIdExhausted,
            nullopt,
            product.getQuantity()
        };
    }

    // Create order
    Order order;

    order.orderId = nextOrderId;
    order.productId = id;
    order.productName = product.getName();
    order.quantity = quantity;
    order.totalAmount = product.getPrice() * quantity;
    order.status = "CONFIRMED";

    // Prepare the result before modifying inventory
    OrderResult result{
        OrderError::None,
        order,
        product.getQuantity() - quantity
    };

    // Record order
    orders.push_back(order);

    // Deduct stock
    product.reduceStock(quantity);

    // Generate next unique order ID
    nextOrderId++;

    return result;
}

// CLI-compatible order placement
bool Inventory::placeOrder(
    int id,
    int quantity,
    bool verbose
) {
    auto result = createOrder(id, quantity);

    if (result.error != OrderError::None) {

        if (verbose) {
            switch (result.error) {

                case OrderError::ProductNotFound:
                    cout << "Product not found!\n";
                    break;

                case OrderError::InvalidQuantity:
                    cout << "Invalid quantity!\n";
                    break;

                case OrderError::InsufficientStock:
                    cout << "Insufficient stock!\n";
                    break;

                case OrderError::AmountOverflow:
                    cout << "Order amount is too large!\n";
                    break;

                case OrderError::OrderIdExhausted:
                    cout << "Order ID limit reached!\n";
                    break;

                default:
                    cout << "Order failed!\n";
            }
        }

        return false;
    }

    if (verbose) {
        const Order& order = result.order.value();

        cout << "\nOrder placed successfully!\n";

        cout << "Order ID: "
             << order.orderId << endl;

        cout << "Product: "
             << order.productName << endl;

        cout << "Total Amount: Rs. "
             << fixed << setprecision(2)
             << order.totalAmount / 100.0 << endl;

        cout << "Remaining Stock: "
             << result.remainingStock << endl;
    }

    return true;
}

// Display order history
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

        cout << "\nTotal: Rs. "
             << fixed << setprecision(2)
             << order.totalAmount / 100.0 << endl;

        cout << "\nStatus: " << order.status;

        cout << "\n---------------------------\n";
    }
}

// Retrieve available stock
int Inventory::getStock(int id) const {
    lock_guard<mutex> lock(inventoryMutex);

    auto it = products.find(id);

    if (it == products.end()) {
        return -1;
    }

    return it->second.getQuantity();
}

// Retrieve total order count
int Inventory::getOrderCount() const {
    lock_guard<mutex> lock(inventoryMutex);

    return static_cast<int>(orders.size());
}

// Retrieve all products for REST API
vector<Product> Inventory::getAllProducts() const {
    lock_guard<mutex> lock(inventoryMutex);

    vector<Product> result;

    result.reserve(products.size());

    for (const auto& entry : products) {
        result.push_back(entry.second);
    }

    return result;
}

// Retrieve order history for REST API
vector<Order> Inventory::getAllOrders() const {
    lock_guard<mutex> lock(inventoryMutex);

    return orders;
}
