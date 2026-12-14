
#pragma once

#include "Product.h"
#include "Order.h"
#include <unordered_map>
#include <vector>
#include <mutex>
#include <optional>

// Possible order outcomes
enum class OrderError {
    None,
    ProductNotFound,
    InvalidQuantity,
    InsufficientStock,
    AmountOverflow,
    OrderIdExhausted
};

// Structured order result
struct OrderResult {
    OrderError error;
    std::optional<Order> order;
    int remainingStock;
};

class Inventory {
private:
    std::unordered_map<int, Product> products;
    std::vector<Order> orders;
    int nextOrderId = 1001;
    mutable std::mutex inventoryMutex;

public:
    bool addProduct(const Product& product);

    void displayProducts() const;

    std::optional<Product> searchProduct(int id) const;

    bool placeOrder(
        int id,
        int quantity,
        bool verbose = true
    );

    void displayOrders() const;

    int getStock(int id) const;

    int getOrderCount() const;

    std::vector<Product> getAllProducts() const;

    // REST API order processing
    OrderResult createOrder(int id, int quantity);

    std::vector<Order> getAllOrders() const;
};
