#pragma once

#include <string>
#include <stdexcept>

class Product {
private:
    int id;
    std::string name;
    long long priceInPaise;
    int quantity;

public:
    Product(int id, std::string name,
            long long priceInPaise, int quantity)
        : id(id), name(name),
          priceInPaise(priceInPaise),
          quantity(quantity) {
        
        if (id <= 0 || name.empty() ||
            priceInPaise < 0 || quantity < 0) {
            throw std::invalid_argument("Invalid product");
        }
    }

    int getId() const {
        return id;
    }

    std::string getName() const {
        return name;
    }

    long long getPrice() const {
        return priceInPaise;
    }

    int getQuantity() const {
        return quantity;
    }

    bool reduceStock(int amount) {
        if (amount <= 0 || amount > quantity) {
            return false;
        }

        quantity -= amount;
        return true;
    }
};