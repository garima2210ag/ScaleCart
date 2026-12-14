#pragma once

#include "Product.h"
#include "Order.h"
#include <unordered_map>
#include <vector>
#include <mutex>
#include <optional>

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

    bool placeOrder(int id, int quantity,
                    bool verbose = true);

    void displayOrders() const;

    int getStock(int id) const;

    int getOrderCount() const;
};