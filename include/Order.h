#pragma once

#include <string>

struct Order {
    int orderId;
    int productId;
    std::string productName;
    int quantity;
    long long totalAmount;
    std::string status;
};