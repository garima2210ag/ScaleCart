#pragma once

#include <drogon/orm/DbClient.h>
#include <json/json.h>

#include <string>
#include <vector>
#include <optional>
#include <cstddef>
#include <functional>
#include <exception>

struct DatabaseProduct {
    int id;
    std::string name;
    long long priceInPaise;
    long long quantity;
};

class DatabaseManager {

private:
    drogon::orm::DbClientPtr client;

    static std::string quoteConnectionValue(
        const std::string& value
    );

public:
    explicit DatabaseManager(
        std::size_t connectionCount = 4
    );

    bool testConnection() const;

    std::vector<DatabaseProduct>
    getAllProducts() const;

    std::optional<DatabaseProduct>
    getProductById(int productId) const;

    using ErrorCallback =
        std::function<void(std::exception_ptr)>;

    using ProductsCallback =
        std::function<void(std::vector<DatabaseProduct>)>;

    using ProductCallback =
        std::function<void(std::optional<DatabaseProduct>)>;

    using OrderCallback =
        std::function<void(Json::Value)>;

    using OrdersCallback =
        std::function<void(Json::Value)>;

    using WarehousesCallback =
        std::function<void(Json::Value)>;

    using WarehouseStockCallback =
        std::function<void(long long)>;

    using AllocationCallback =
        std::function<void(Json::Value)>;

    void getAllProductsAsync(
        ProductsCallback onSuccess,
        ErrorCallback onError
    ) const;

    void getProductByIdAsync(
        int productId,
        ProductCallback onSuccess,
        ErrorCallback onError
    ) const;

    void createProductAsync(
        int productId,
        const std::string& name,
        long long priceInPaise,
        int quantity,
        ProductCallback onSuccess,
        ErrorCallback onError
    ) const;

    // Standard transactional order processing
    void placeOrderAsync(
        int productId,
        int quantity,
        OrderCallback onSuccess,
        ErrorCallback onError
    ) const;

    // Persistent idempotent order processing
    void placeOrderIdempotentAsync(
        const std::string& idempotencyKey,
        int productId,
        int quantity,
        OrderCallback onSuccess,
        ErrorCallback onError
    ) const;

    // Persistent asynchronous order status
    void getOrderStatusAsync(
        const std::string& key,
        OrderCallback onSuccess,
        ErrorCallback onError
    ) const;

    void getAllOrdersAsync(
        OrdersCallback onSuccess,
        ErrorCallback onError
    ) const;

    void getAllWarehousesAsync(
        WarehousesCallback onSuccess,
        ErrorCallback onError
    ) const;

    void getWarehouseStockAsync(
        int productId,
        WarehouseStockCallback onSuccess,
        ErrorCallback onError
    ) const;

    void previewAllocationAsync(
        int productId,
        int quantity,
        AllocationCallback onSuccess,
        ErrorCallback onError
    ) const;
};