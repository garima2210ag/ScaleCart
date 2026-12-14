
#include <drogon/drogon.h>
#include <iostream>
#include <functional>
#include <algorithm>

#include "Inventory.h"
#include "WarehouseManager.h"

using namespace drogon;

// Shared backend engines
Inventory inventory;
WarehouseManager warehouseManager;


// Convert product to JSON
Json::Value productToJson(const Product& product) {

    Json::Value data;

    data["id"] = product.getId();
    data["name"] = product.getName();

    data["priceInPaise"] =
        static_cast<Json::Int64>(product.getPrice());

    data["price"] = product.getPrice() / 100.0;
    data["quantity"] = product.getQuantity();

    return data;
}


// Convert order to JSON
Json::Value orderToJson(const Order& order) {

    Json::Value data;

    data["orderId"] = order.orderId;
    data["productId"] = order.productId;
    data["productName"] = order.productName;
    data["quantity"] = order.quantity;

    data["totalAmountInPaise"] =
        static_cast<Json::Int64>(order.totalAmount);

    data["totalAmount"] = order.totalAmount / 100.0;
    data["status"] = order.status;

    return data;
}


// Convert warehouse to JSON
Json::Value warehouseToJson(const Warehouse& warehouse) {

    Json::Value data;

    data["warehouseId"] = warehouse.warehouseId;
    data["name"] = warehouse.name;
    data["distanceKm"] = warehouse.distance;

    Json::Value stockList(Json::arrayValue);

    for (const auto& entry : warehouse.stock) {

        Json::Value stockItem;

        stockItem["productId"] = entry.first;
        stockItem["quantity"] = entry.second;

        stockList.append(stockItem);
    }

    data["stock"] = stockList;

    return data;
}


// Convert allocation to JSON
Json::Value allocationToJson(const Allocation& allocation) {

    Json::Value data;

    data["warehouseId"] = allocation.warehouseId;
    data["warehouseName"] = allocation.warehouseName;
    data["quantity"] = allocation.quantity;
    data["distanceKm"] = allocation.distance;

    data["costScore"] = static_cast<Json::Int64>(
        1LL * allocation.quantity * allocation.distance
    );

    return data;
}


// Reusable HTTP JSON response helper
HttpResponsePtr makeResponse(
    const Json::Value& data,
    HttpStatusCode status
) {

    auto response =
        HttpResponse::newHttpJsonResponse(data);

    response->setStatusCode(status);

    return response;
}


int main() {

    // Initialize regular product inventory
    inventory.addProduct(
        Product(101, "Headphones", 199900, 100)
    );

    inventory.addProduct(
        Product(102, "Keyboard", 149900, 50)
    );

    inventory.addProduct(
        Product(103, "Mouse", 79900, 75)
    );


    // Initialize warehouse inventory
    warehouseManager.addWarehouse({
        1,
        "Warehouse A",
        10,
        {
            {101, 5},
            {102, 15},
            {103, 20}
        }
    });

    warehouseManager.addWarehouse({
        2,
        "Warehouse B",
        25,
        {
            {101, 20},
            {102, 25},
            {103, 30}
        }
    });

    warehouseManager.addWarehouse({
        3,
        "Warehouse C",
        60,
        {
            {101, 50},
            {102, 40},
            {103, 60}
        }
    });


    // Endpoint 1: Health check
    app().registerHandler(
        "/health",

        [](const HttpRequestPtr& req,
           std::function<void(const HttpResponsePtr&)>&& callback) {

            Json::Value response;

            response["status"] = "healthy";
            response["service"] = "ScaleCart";
            response["version"] = "1.0.0";
            response["message"] = "ScaleCart API is running";

            callback(makeResponse(response, k200OK));
        },

        {Get}
    );


    // Endpoint 2: Retrieve all products
    app().registerHandler(
        "/products",

        [](const HttpRequestPtr& req,
           std::function<void(const HttpResponsePtr&)>&& callback) {

            auto products = inventory.getAllProducts();

            std::sort(
                products.begin(),
                products.end(),
                [](const Product& a, const Product& b) {
                    return a.getId() < b.getId();
                }
            );

            Json::Value productList(Json::arrayValue);

            for (const auto& product : products) {

                productList.append(
                    productToJson(product)
                );
            }

            Json::Value response;

            response["success"] = true;

            response["count"] =
                static_cast<Json::UInt64>(products.size());

            response["products"] = productList;

            callback(makeResponse(response, k200OK));
        },

        {Get}
    );


    // Endpoint 3: Retrieve product by ID
    app().registerHandler(
        "/products/{1}",

        [](const HttpRequestPtr& req,
           std::function<void(const HttpResponsePtr&)>&& callback,
           int productId) {

            auto product = inventory.searchProduct(productId);

            Json::Value response;

            if (!product.has_value()) {

                response["success"] = false;
                response["message"] = "Product not found";

                callback(makeResponse(
                    response, k404NotFound
                ));

                return;
            }

            response["success"] = true;
            response["product"] = productToJson(*product);

            callback(makeResponse(response, k200OK));
        },

        {Get}
    );


    // Endpoint 4: Create product
    app().registerHandler(
        "/products",

        [](const HttpRequestPtr& req,
           std::function<void(const HttpResponsePtr&)>&& callback) {

            auto json = req->getJsonObject();

            Json::Value response;

            if (
                !json ||
                !json->isObject() ||
                !json->isMember("id") ||
                !json->isMember("name") ||
                !json->isMember("priceInPaise") ||
                !json->isMember("quantity") ||
                !(*json)["id"].isInt() ||
                !(*json)["name"].isString() ||
                !(*json)["priceInPaise"].isInt64() ||
                !(*json)["quantity"].isInt()
            ) {

                response["success"] = false;
                response["message"] =
                    "Invalid or missing product fields";

                callback(makeResponse(
                    response, k400BadRequest
                ));

                return;
            }

            int id = (*json)["id"].asInt();

            std::string name =
                (*json)["name"].asString();

            long long price =
                (*json)["priceInPaise"].asInt64();

            int quantity =
                (*json)["quantity"].asInt();

            if (
                id <= 0 ||
                name.empty() ||
                price < 0 ||
                quantity < 0
            ) {

                response["success"] = false;
                response["message"] =
                    "Invalid product values";

                callback(makeResponse(
                    response, k400BadRequest
                ));

                return;
            }

            Product product(id, name, price, quantity);

            if (!inventory.addProduct(product)) {

                response["success"] = false;
                response["message"] =
                    "Product ID already exists";

                callback(makeResponse(
                    response, k409Conflict
                ));

                return;
            }

            response["success"] = true;
            response["message"] =
                "Product created successfully";

            response["product"] = productToJson(product);

            auto httpResponse =
                makeResponse(response, k201Created);

            httpResponse->addHeader(
                "Location",
                "/products/" + std::to_string(id)
            );

            callback(httpResponse);
        },

        {Post}
    );


    // Endpoint 5: Place order
    app().registerHandler(
        "/orders",

        [](const HttpRequestPtr& req,
           std::function<void(const HttpResponsePtr&)>&& callback) {

            auto json = req->getJsonObject();

            Json::Value response;

            if (
                !json ||
                !json->isObject() ||
                !json->isMember("productId") ||
                !json->isMember("quantity") ||
                !(*json)["productId"].isInt() ||
                !(*json)["quantity"].isInt()
            ) {

                response["success"] = false;
                response["message"] =
                    "Invalid or missing order fields";

                callback(makeResponse(
                    response, k400BadRequest
                ));

                return;
            }

            int productId =
                (*json)["productId"].asInt();

            int quantity =
                (*json)["quantity"].asInt();

            if (productId <= 0 || quantity <= 0) {

                response["success"] = false;
                response["message"] =
                    "Product ID and quantity must be positive";

                callback(makeResponse(
                    response, k400BadRequest
                ));

                return;
            }

            OrderResult result =
                inventory.createOrder(productId, quantity);

            response["success"] = false;

            switch (result.error) {

                case OrderError::ProductNotFound:

                    response["message"] =
                        "Product not found";

                    callback(makeResponse(
                        response, k404NotFound
                    ));

                    return;

                case OrderError::InvalidQuantity:

                    response["message"] =
                        "Invalid quantity";

                    callback(makeResponse(
                        response, k400BadRequest
                    ));

                    return;

                case OrderError::InsufficientStock:

                    response["message"] =
                        "Insufficient stock";

                    response["availableStock"] =
                        result.remainingStock;

                    callback(makeResponse(
                        response, k409Conflict
                    ));

                    return;

                case OrderError::AmountOverflow:

                    response["message"] =
                        "Order amount is too large";

                    callback(makeResponse(
                        response, k400BadRequest
                    ));

                    return;

                case OrderError::OrderIdExhausted:

                    response["message"] =
                        "Order ID limit reached";

                    callback(makeResponse(
                        response, k500InternalServerError
                    ));

                    return;

                case OrderError::None:
                    break;
            }

            response["success"] = true;
            response["message"] =
                "Order placed successfully";

            response["order"] =
                orderToJson(result.order.value());

            response["remainingStock"] =
                result.remainingStock;

            callback(makeResponse(
                response, k201Created
            ));
        },

        {Post}
    );


    // Endpoint 6: Retrieve order history
    app().registerHandler(
        "/orders",

        [](const HttpRequestPtr& req,
           std::function<void(const HttpResponsePtr&)>&& callback) {

            auto orders = inventory.getAllOrders();

            Json::Value orderList(Json::arrayValue);

            for (const auto& order : orders) {

                orderList.append(orderToJson(order));
            }

            Json::Value response;

            response["success"] = true;

            response["count"] =
                static_cast<Json::UInt64>(orders.size());

            response["orders"] = orderList;

            callback(makeResponse(response, k200OK));
        },

        {Get}
    );


    // Endpoint 7: Retrieve all warehouses
    app().registerHandler(
        "/warehouses",

        [](const HttpRequestPtr& req,
           std::function<void(const HttpResponsePtr&)>&& callback) {

            auto warehouses =
                warehouseManager.getAllWarehouses();

            Json::Value warehouseList(Json::arrayValue);

            for (const auto& warehouse : warehouses) {

                warehouseList.append(
                    warehouseToJson(warehouse)
                );
            }

            Json::Value response;

            response["success"] = true;

            response["count"] =
                static_cast<Json::UInt64>(warehouses.size());

            response["warehouses"] = warehouseList;

            callback(makeResponse(response, k200OK));
        },

        {Get}
    );


    // Endpoint 8: Retrieve total warehouse stock
    app().registerHandler(
        "/warehouses/stock/{1}",

        [](const HttpRequestPtr& req,
           std::function<void(const HttpResponsePtr&)>&& callback,
           int productId) {

            Json::Value response;

            if (productId <= 0) {

                response["success"] = false;
                response["message"] =
                    "Invalid product ID";

                callback(makeResponse(
                    response, k400BadRequest
                ));

                return;
            }

            int totalStock =
                warehouseManager.getTotalStock(productId);

            response["success"] = true;
            response["productId"] = productId;
            response["totalStock"] = totalStock;

            callback(makeResponse(response, k200OK));
        },

        {Get}
    );


    // Endpoint 9: Allocate warehouse inventory
    app().registerHandler(
        "/warehouses/allocate",

        [](const HttpRequestPtr& req,
           std::function<void(const HttpResponsePtr&)>&& callback) {

            auto json = req->getJsonObject();

            Json::Value response;

            if (
                !json ||
                !json->isObject() ||
                !json->isMember("productId") ||
                !json->isMember("quantity") ||
                !(*json)["productId"].isInt() ||
                !(*json)["quantity"].isInt()
            ) {

                response["success"] = false;
                response["message"] =
                    "Invalid or missing allocation fields";

                callback(makeResponse(
                    response, k400BadRequest
                ));

                return;
            }

            int productId =
                (*json)["productId"].asInt();

            int quantity =
                (*json)["quantity"].asInt();

            if (productId <= 0 || quantity <= 0) {

                response["success"] = false;
                response["message"] =
                    "Product ID and quantity must be positive";

                callback(makeResponse(
                    response, k400BadRequest
                ));

                return;
            }

            // Check whether the product exists in warehouses
            auto warehouses =
                warehouseManager.getAllWarehouses();

            bool productExists = false;

            for (const auto& warehouse : warehouses) {

                if (
                    warehouse.stock.find(productId)
                    != warehouse.stock.end()
                ) {

                    productExists = true;
                    break;
                }
            }

            if (!productExists) {

                response["success"] = false;
                response["message"] =
                    "Product not found in warehouses";

                callback(makeResponse(
                    response, k404NotFound
                ));

                return;
            }

            // Execute atomic warehouse allocation
            auto allocations =
                warehouseManager.allocateOrder(
                    productId,
                    quantity
                );

            if (allocations.empty()) {

                response["success"] = false;
                response["message"] =
                    "Insufficient warehouse stock";

                response["availableStock"] =
                    warehouseManager.getTotalStock(productId);

                callback(makeResponse(
                    response, k409Conflict
                ));

                return;
            }

            Json::Value allocationList(Json::arrayValue);

            long long totalCostScore = 0;
            int totalAllocated = 0;

            for (const auto& allocation : allocations) {

                allocationList.append(
                    allocationToJson(allocation)
                );

                totalAllocated += allocation.quantity;

                totalCostScore +=
                    1LL * allocation.quantity *
                    allocation.distance;
            }

            response["success"] = true;
            response["message"] =
                "Warehouse allocation successful";

            response["productId"] = productId;
            response["requestedQuantity"] = quantity;
            response["allocatedQuantity"] = totalAllocated;

            response["warehousesUsed"] =
                static_cast<Json::UInt64>(allocations.size());

            response["totalCostScore"] =
                static_cast<Json::Int64>(totalCostScore);

            response["costUnit"] = "unit-km";

            response["remainingStock"] =
                warehouseManager.getTotalStock(productId);

            response["allocations"] = allocationList;

            callback(makeResponse(response, k200OK));
        },

        {Post}
    );


    // Server startup information
    std::cout << "================================\n";
    std::cout << "     SCALECART API SERVER\n";
    std::cout << "================================\n";

    std::cout << "Server: http://127.0.0.1:8080\n";

    std::cout << "Available endpoints:\n";

    std::cout << "GET /health\n";
    std::cout << "GET /products\n";
    std::cout << "GET /products/{id}\n";
    std::cout << "POST /products\n";
    std::cout << "POST /orders\n";
    std::cout << "GET /orders\n";

    std::cout << "GET /warehouses\n";
    std::cout << "GET /warehouses/stock/{id}\n";
    std::cout << "POST /warehouses/allocate\n";


    // Start multithreaded HTTP server
    app()
        .addListener("127.0.0.1", 8080)
        .setThreadNum(4)
        .run();

    return 0;
}
