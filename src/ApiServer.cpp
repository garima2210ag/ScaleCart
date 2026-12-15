#include "Config.h"
#include <drogon/drogon.h>

#include "MessageQueue.h"
#include "DatabaseManager.h"
#include "CacheManager.h"

#include <thread>
#include <atomic>
#include <iostream>
#include <functional>
#include <memory>
#include <utility>
#include <exception>
#include <string>

using namespace drogon;

std::unique_ptr<DatabaseManager> database;
std::unique_ptr<CacheManager> cache;

using ResponseCallback =
    std::function<void(const HttpResponsePtr&)>;

using SharedResponse =
    std::shared_ptr<ResponseCallback>;

// Convert database product to JSON
Json::Value productToJson(const DatabaseProduct& product) {
    Json::Value data;

    data["id"] = product.id;
    data["name"] = product.name;
    data["priceInPaise"] =
        static_cast<Json::Int64>(product.priceInPaise);
    data["price"] = product.priceInPaise / 100.0;
    data["quantity"] =
        static_cast<Json::Int64>(product.quantity);

    return data;
}

// HTTP response helpers
HttpResponsePtr makeResponse(
    const Json::Value& data,
    HttpStatusCode status
) {
    auto response = HttpResponse::newHttpJsonResponse(data);
    response->setStatusCode(status);
    return response;
}

HttpResponsePtr makeErrorResponse(
    const std::string& message,
    HttpStatusCode status
) {
    Json::Value response;
    response["success"] = false;
    response["message"] = message;

    return makeResponse(response, status);
}

void handleDatabaseError(
    const ResponseCallback& callback
) {
    std::cerr << "Database query failed.\n";

    callback(makeErrorResponse(
        "Database operation failed",
        k503ServiceUnavailable
    ));
}

auto databaseErrorCallback(SharedResponse respond) {
    return [respond](std::exception_ptr) {
        handleDatabaseError(*respond);
    };
}

bool validIdempotencyKey(const std::string& key) {
    if (key.empty() || key.size() > 128) {
        return false;
    }

    for (unsigned char ch : key) {
        if (ch < 33 || ch > 126) {
            return false;
        }
    }

    return true;
}

void sendBusinessResponse(
    SharedResponse respond,
    Json::Value result,
    HttpStatusCode successStatus
) {
    if (!result.isObject() ||
        !result.isMember("success") ||
        !result["success"].isBool()) {

        (*respond)(makeErrorResponse(
            "Invalid database response",
            k500InternalServerError
        ));
        return;
    }

    if (result["success"].asBool()) {
        (*respond)(makeResponse(result, successStatus));
        return;
    }

    if (!result["error"].isString()) {
        (*respond)(makeErrorResponse(
            "Invalid database error response",
            k500InternalServerError
        ));
        return;
    }

    const std::string error = result["error"].asString();

    HttpStatusCode status = k500InternalServerError;

    if (error == "INVALID_INPUT" ||
        error == "AMOUNT_OVERFLOW" ||
        error == "INVALID_IDEMPOTENCY_KEY") {

        status = k400BadRequest;

    } else if (error == "PRODUCT_NOT_FOUND") {

        status = k404NotFound;

    } else if (error == "INSUFFICIENT_STOCK" ||
               error == "IDEMPOTENCY_CONFLICT") {

        status = k409Conflict;

    } else {
        (*respond)(makeErrorResponse(
            "Unexpected processing error",
            k500InternalServerError
        ));
        return;
    }

    (*respond)(makeResponse(result, status));
}

void sendCachedResponse(
    SharedResponse respond,
    const Json::Value& data,
    const std::string& cacheStatus
) {
    auto response = makeResponse(data, k200OK);
    response->addHeader("X-Cache", cacheStatus);
    (*respond)(response);
}

int main() {

    // Initialize PostgreSQL
    try {
        database = std::make_unique<DatabaseManager>(4);

        if (!database->testConnection()) {
            std::cerr << "Database connection failed.\n";
            return 1;
        }

        std::cout << "PostgreSQL connected successfully.\n";

    } catch (const std::exception&) {
        std::cerr << "Failed to initialize PostgreSQL.\n";
        return 1;
    }

    // Initialize Redis
    try {
        cache = std::make_unique<CacheManager>();
        std::cout << "Redis client initialized.\n";

    } catch (const std::exception&) {
        std::cerr << "Redis initialization failed.\n";
        std::cerr << "Continuing without cache.\n";
    }

    // ==========================================
    // Endpoint 1: Health check
    // ==========================================

    app().registerHandler(
        "/health",

        [](const HttpRequestPtr&,
           ResponseCallback&& callback) {

            Json::Value response;

            response["status"] = "healthy";
            response["service"] = "ScaleCart";
            response["version"] = "1.0.0";
            response["message"] = "ScaleCart API is running";

            callback(makeResponse(response, k200OK));
        },

        {Get}
    );

    // ==========================================
    // Endpoint 2: Cached product list
    // ==========================================

    app().registerHandler(
        "/products",

        [](const HttpRequestPtr&,
           ResponseCallback&& callback) {

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            const std::string key =
                CacheManager::productsKey();

            auto loadDatabase = [respond, key]() {

                try {
                    database->getAllProductsAsync(

                        [respond, key](
                            std::vector<DatabaseProduct> products
                        ) {
                            Json::Value list(Json::arrayValue);

                            for (const auto& product : products) {
                                list.append(productToJson(product));
                            }

                            Json::Value response;

                            response["success"] = true;
                            response["count"] =
                                static_cast<Json::UInt64>(
                                    products.size()
                                );

                            response["products"] = std::move(list);

                            if (cache) {
                                cache->set(key, response);
                            }

                            sendCachedResponse(
                                respond,
                                response,
                                cache ? "MISS" : "BYPASS"
                            );
                        },

                        databaseErrorCallback(respond)
                    );

                } catch (const std::exception&) {
                    handleDatabaseError(*respond);
                }
            };

            if (!cache) {
                loadDatabase();
                return;
            }

            cache->get(
                key,

                [respond, loadDatabase](
                    std::optional<Json::Value> cached
                ) {
                    if (cached.has_value()) {
                        sendCachedResponse(
                            respond,
                            *cached,
                            "HIT"
                        );
                    } else {
                        loadDatabase();
                    }
                }
            );
        },

        {Get}
    );

    // ==========================================
    // Endpoint 3: Cached individual product
    // ==========================================

    app().registerHandler(
        "/products/{1}",

        [](const HttpRequestPtr&,
           ResponseCallback&& callback,
           int productId) {

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            const std::string key =
                CacheManager::productKey(productId);

            auto loadDatabase =
                [respond, key, productId]() {

                try {
                    database->getProductByIdAsync(
                        productId,

                        [respond, key](
                            std::optional<DatabaseProduct> product
                        ) {
                            if (!product.has_value()) {
                                (*respond)(makeErrorResponse(
                                    "Product not found",
                                    k404NotFound
                                ));
                                return;
                            }

                            Json::Value response;

                            response["success"] = true;
                            response["product"] =
                                productToJson(*product);

                            if (cache) {
                                cache->set(key, response);
                            }

                            sendCachedResponse(
                                respond,
                                response,
                                cache ? "MISS" : "BYPASS"
                            );
                        },

                        databaseErrorCallback(respond)
                    );

                } catch (const std::exception&) {
                    handleDatabaseError(*respond);
                }
            };

            if (!cache) {
                loadDatabase();
                return;
            }

            cache->get(
                key,

                [respond, loadDatabase](
                    std::optional<Json::Value> cached
                ) {
                    if (cached.has_value()) {
                        sendCachedResponse(
                            respond,
                            *cached,
                            "HIT"
                        );
                    } else {
                        loadDatabase();
                    }
                }
            );
        },

        {Get}
    );

    // ==========================================
    // Endpoint 4: Create product
    // ==========================================

    app().registerHandler(
        "/products",

        [](const HttpRequestPtr& req,
           ResponseCallback&& callback) {

            auto json = req->getJsonObject();

            if (!json ||
                !json->isObject() ||
                !json->isMember("id") ||
                !json->isMember("name") ||
                !json->isMember("priceInPaise") ||
                !json->isMember("quantity") ||
                !(*json)["id"].isInt() ||
                !(*json)["name"].isString() ||
                !(*json)["priceInPaise"].isInt64() ||
                !(*json)["quantity"].isInt()) {

                callback(makeErrorResponse(
                    "Invalid or missing product fields",
                    k400BadRequest
                ));
                return;
            }

            int id = (*json)["id"].asInt();
            std::string name = (*json)["name"].asString();
            long long price = (*json)["priceInPaise"].asInt64();
            int quantity = (*json)["quantity"].asInt();

            const auto first =
                name.find_first_not_of(" \t\r\n");

            if (first != std::string::npos) {

                const auto last =
                    name.find_last_not_of(" \t\r\n");

                name = name.substr(first, last - first + 1);

            } else {
                name.clear();
            }

            if (id <= 0 ||
                name.empty() ||
                name.size() > 150 ||
                name.find('\0') != std::string::npos ||
                price < 0 ||
                quantity < 0) {

                callback(makeErrorResponse(
                    "Invalid product values",
                    k400BadRequest
                ));
                return;
            }

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            try {
                database->createProductAsync(
                    id,
                    name,
                    price,
                    quantity,

                    [respond](
                        std::optional<DatabaseProduct> product
                    ) {
                        if (!product.has_value()) {
                            (*respond)(makeErrorResponse(
                                "Product ID already exists",
                                k409Conflict
                            ));
                            return;
                        }

                        Json::Value response;

                        response["success"] = true;
                        response["message"] =
                            "Product created successfully";
                        response["product"] =
                            productToJson(*product);

                        auto httpResponse =
                            makeResponse(response, k201Created);

                        httpResponse->addHeader(
                            "Location",
                            "/products/" +
                            std::to_string(product->id)
                        );

                        auto finish = [respond, httpResponse]() {
                            (*respond)(httpResponse);
                        };

                        if (cache) {
                            cache->invalidateProducts(
                                product->id,
                                finish
                            );
                        } else {
                            finish();
                        }
                    },

                    databaseErrorCallback(respond)
                );

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Post}
    );

    // ==========================================
    // Endpoint 5: Transactional order processing
    // ==========================================

    app().registerHandler(
        "/orders",

        [](const HttpRequestPtr& req,
           ResponseCallback&& callback) {

            auto json = req->getJsonObject();

            if (!json ||
                !json->isObject() ||
                !json->isMember("productId") ||
                !json->isMember("quantity") ||
                !(*json)["productId"].isInt() ||
                !(*json)["quantity"].isInt()) {

                callback(makeErrorResponse(
                    "Invalid or missing order fields",
                    k400BadRequest
                ));
                return;
            }

            int productId = (*json)["productId"].asInt();
            int quantity = (*json)["quantity"].asInt();

            if (productId <= 0 || quantity <= 0) {
                callback(makeErrorResponse(
                    "Invalid product ID or quantity",
                    k400BadRequest
                ));
                return;
            }

            const auto& headers = req->headers();

            const bool hasIdempotencyKey =
                headers.find("idempotency-key") != headers.end();

            const std::string idempotencyKey =
                req->getHeader("Idempotency-Key");

            if (hasIdempotencyKey &&
                !validIdempotencyKey(idempotencyKey)) {

                Json::Value response;

                response["success"] = false;
                response["error"] = "INVALID_IDEMPOTENCY_KEY";
                response["message"] =
                    "Idempotency key must contain 1-128 visible ASCII characters";

                callback(makeResponse(response, k400BadRequest));
                return;
            }

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            auto onSuccess =
                [respond, productId](Json::Value result) {

                const bool successful =
                    result["success"].asBool();

                const bool replay =
                    result.get("idempotentReplay", false).asBool();

                auto finish =
                    [respond, result = std::move(result)]() {

                    sendBusinessResponse(
                        respond,
                        result,
                        k201Created
                    );
                };

                if (successful && !replay && cache) {
                    cache->invalidateProducts(
                        productId,
                        finish
                    );
                } else {
                    finish();
                }
            };

            auto onError = databaseErrorCallback(respond);

            try {
                if (hasIdempotencyKey) {

                    database->placeOrderIdempotentAsync(
                        idempotencyKey,
                        productId,
                        quantity,
                        onSuccess,
                        onError
                    );

                } else {

                    database->placeOrderAsync(
                        productId,
                        quantity,
                        onSuccess,
                        onError
                    );
                }

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Post}
    );

    // ==========================================
    // Endpoint 6: Persistent order history
    // ==========================================

    app().registerHandler(
        "/orders",

        [](const HttpRequestPtr&,
           ResponseCallback&& callback) {

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            try {
                database->getAllOrdersAsync(

                    [respond](Json::Value orders) {

                        Json::Value response;

                        response["success"] = true;
                        response["count"] =
                            static_cast<Json::UInt64>(
                                orders.size()
                            );

                        response["orders"] = std::move(orders);

                        (*respond)(makeResponse(
                            response,
                            k200OK
                        ));
                    },

                    databaseErrorCallback(respond)
                );

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Get}
    );

    // ==========================================
    // Endpoint 7: Warehouse inventory
    // ==========================================

    app().registerHandler(
        "/warehouses",

        [](const HttpRequestPtr&,
           ResponseCallback&& callback) {

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            try {
                database->getAllWarehousesAsync(

                    [respond](Json::Value warehouses) {

                        Json::Value response;

                        response["success"] = true;
                        response["count"] =
                            static_cast<Json::UInt64>(
                                warehouses.size()
                            );

                        response["warehouses"] =
                            std::move(warehouses);

                        (*respond)(makeResponse(
                            response,
                            k200OK
                        ));
                    },

                    databaseErrorCallback(respond)
                );

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Get}
    );

    // ==========================================
    // Endpoint 8: Authoritative warehouse stock
    // ==========================================

    app().registerHandler(
        "/warehouses/stock/{1}",

        [](const HttpRequestPtr&,
           ResponseCallback&& callback,
           int productId) {

            if (productId <= 0) {
                callback(makeErrorResponse(
                    "Invalid product ID",
                    k400BadRequest
                ));
                return;
            }

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            try {
                database->getWarehouseStockAsync(
                    productId,

                    [respond, productId](long long totalStock) {

                        Json::Value response;

                        response["success"] = true;
                        response["productId"] = productId;
                        response["totalStock"] =
                            static_cast<Json::Int64>(totalStock);

                        (*respond)(makeResponse(
                            response,
                            k200OK
                        ));
                    },

                    databaseErrorCallback(respond)
                );

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Get}
    );

    // ==========================================
    // Endpoint 9: Warehouse allocation preview
    // ==========================================

    app().registerHandler(
        "/warehouses/allocate",

        [](const HttpRequestPtr& req,
           ResponseCallback&& callback) {

            auto json = req->getJsonObject();

            if (!json ||
                !json->isObject() ||
                !json->isMember("productId") ||
                !json->isMember("quantity") ||
                !(*json)["productId"].isInt() ||
                !(*json)["quantity"].isInt()) {

                callback(makeErrorResponse(
                    "Invalid or missing allocation fields",
                    k400BadRequest
                ));
                return;
            }

            int productId = (*json)["productId"].asInt();
            int quantity = (*json)["quantity"].asInt();

            if (productId <= 0 || quantity <= 0) {
                callback(makeErrorResponse(
                    "Invalid product ID or quantity",
                    k400BadRequest
                ));
                return;
            }

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            try {
                database->previewAllocationAsync(
                    productId,
                    quantity,

                    [respond](Json::Value result) {
                        sendBusinessResponse(
                            respond,
                            std::move(result),
                            k200OK
                        );
                    },

                    databaseErrorCallback(respond)
                );

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Post}
    );

    // ==========================================
    // Endpoint 10: Redis cache monitoring
    // ==========================================

    app().registerHandler(
        "/cache/stats",

        [](const HttpRequestPtr&,
           ResponseCallback&& callback) {

            if (!cache) {
                callback(makeErrorResponse(
                    "Cache client unavailable",
                    k503ServiceUnavailable
                ));
                return;
            }

            callback(makeResponse(
                cache->getStats(),
                k200OK
            ));
        },

        {Get}
    );

    // ==========================================
    // Endpoint 11: Asynchronous order submission
    // ==========================================

    app().registerHandler(
        "/orders/async",

        [](const HttpRequestPtr& req,
           ResponseCallback&& callback) {

            auto json = req->getJsonObject();

            if (!json ||
                !json->isObject() ||
                !(*json)["productId"].isInt() ||
                !(*json)["quantity"].isInt()) {

                callback(makeErrorResponse(
                    "Invalid order fields",
                    k400BadRequest
                ));
                return;
            }

            int productId = (*json)["productId"].asInt();
            int quantity = (*json)["quantity"].asInt();

            std::string key =
                req->getHeader("Idempotency-Key");

            if (productId <= 0 ||
                quantity <= 0 ||
                !validIdempotencyKey(key)) {

                callback(makeErrorResponse(
                    "Positive product ID, quantity and valid Idempotency-Key required",
                    k400BadRequest
                ));
                return;
            }

            Json::Value message;

            message["productId"] = productId;
            message["quantity"] = quantity;
            message["idempotencyKey"] = key;

            Json::StreamWriterBuilder builder;
            builder["indentation"] = "";

            std::string payload =
                Json::writeString(builder, message);

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            static std::atomic<int> activePublishers{0};

            if (activePublishers.fetch_add(1) >= 16) {

                activePublishers.fetch_sub(1);

                (*respond)(makeErrorResponse(
                    "Publisher busy. Retry with the same key.",
                    k503ServiceUnavailable
                ));
                return;
            }

            try {
                std::thread(
                    [respond, payload, key]() {

                        HttpResponsePtr response;

                        try {
                            MessageQueue queue;
                            queue.publish(payload);

                            Json::Value result;

                            result["success"] = true;
                            result["status"] = "ACCEPTED";
                            result["idempotencyKey"] = key;
                            result["message"] =
                                "Order accepted for asynchronous processing";

                            response = makeResponse(
                                result,
                                k202Accepted
                            );

                        } catch (const std::exception&) {

                            response = makeErrorResponse(
                                "Publication not confirmed. Retry with the same key.",
                                k503ServiceUnavailable
                            );
                        }

                        activePublishers.fetch_sub(1);

                        (*respond)(response);
                    }
                ).detach();

            } catch (const std::exception&) {

                activePublishers.fetch_sub(1);

                (*respond)(makeErrorResponse(
                    "Unable to start publisher",
                    k503ServiceUnavailable
                ));
            }
        },

        {Post}
    );

    // ==========================================
    // Endpoint 12: Persistent order status
    // ==========================================

    app().registerHandler(
        "/orders/status",

        [](const HttpRequestPtr& req,
           ResponseCallback&& callback) {

            std::string key =
                req->getHeader("Idempotency-Key");

            if (!validIdempotencyKey(key)) {

                callback(makeErrorResponse(
                    "Valid Idempotency-Key required",
                    k400BadRequest
                ));
                return;
            }

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            try {
                database->getOrderStatusAsync(
                    key,

                    [respond](Json::Value result) {

                        auto status =
                            result["success"].asBool()
                                ? k200OK
                                : k404NotFound;

                        (*respond)(
                            makeResponse(result, status)
                        );
                    },

                    databaseErrorCallback(respond)
                );

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Get}
    );

    // ==========================================
    // Start API server
    // ==========================================

    std::cout << "================================\n";
    std::cout << "     SCALECART API SERVER\n";
    std::cout << "================================\n";

    std::cout << "Server: http://127.0.0.1:8080\n";
    std::cout << "Storage: PostgreSQL\n";

    std::cout << "Redis client: "
              << (cache ? "ENABLED" : "DISABLED")
              << "\n";

    std::cout << "Cache TTL: 30 seconds\n";
    std::cout << "Persistent idempotency: ENABLED\n";
    std::cout << "RabbitMQ asynchronous publishing: ENABLED\n";
    std::cout << "Persistent order status: ENABLED\n";
    std::cout << "Database pool size: 4\n";
    std::cout << "HTTP worker threads: 4\n";

    std::cout << "\nActive endpoints:\n";

    std::cout << "GET /health\n";
    std::cout << "GET /products\n";
    std::cout << "GET /products/{id}\n";
    std::cout << "POST /products\n";
    std::cout << "POST /orders\n";
    std::cout << "POST /orders/async\n";
    std::cout << "GET /orders/status\n";
    std::cout << "GET /orders\n";
    std::cout << "GET /warehouses\n";
    std::cout << "GET /warehouses/stock/{id}\n";
    std::cout << "POST /warehouses/allocate\n";
    std::cout << "GET /cache/stats\n";

    app()
        .addListener(Config::get("API_HOST", "127.0.0.1"), Config::getInt("API_PORT", 8080))
        .setThreadNum(4)
        .run();

    return 0;
}
