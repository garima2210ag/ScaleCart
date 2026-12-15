
#include <drogon/drogon.h>
#include <iostream>
#include <functional>
#include <memory>
#include <utility>
#include <exception>

#include "DatabaseManager.h"

using namespace drogon;

// Shared database engine
std::unique_ptr<DatabaseManager> database;

using ResponseCallback =
    std::function<void(const HttpResponsePtr&)>;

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

// Reusable error response helper
HttpResponsePtr makeErrorResponse(
    const std::string& message,
    HttpStatusCode status
) {
    Json::Value response;

    response["success"] = false;
    response["message"] = message;

    return makeResponse(response, status);
}

// Database error handler
void handleDatabaseError(
    const ResponseCallback& callback
) {
    std::cerr << "Database query failed.\n";

    callback(makeErrorResponse(
        "Database operation failed",
        k503ServiceUnavailable
    ));
}

int main() {

    // Initialize PostgreSQL connection pool
    try {
        database = std::make_unique<DatabaseManager>(4);

        if (!database->testConnection()) {
            std::cerr << "Database connection failed.\n";
            return 1;
        }

        std::cout << "PostgreSQL connected successfully.\n";
        std::cout << "Database connection pool initialized.\n";

    } catch (const std::exception&) {
        std::cerr << "Failed to initialize PostgreSQL.\n";

        std::cerr
            << "Check database availability and credentials.\n";

        return 1;
    }

    // Endpoint 1: Health check
    app().registerHandler(
        "/health",

        [](const HttpRequestPtr& req,
           ResponseCallback&& callback) {

            Json::Value response;

            response["status"] = "healthy";
            response["service"] = "ScaleCart";
            response["version"] = "1.0.0";

            response["message"] =
                "ScaleCart API is running";

            callback(makeResponse(response, k200OK));
        },

        {Get}
    );

    // Endpoint 2: Retrieve all products from PostgreSQL
    app().registerHandler(
        "/products",

        [](const HttpRequestPtr& req,
           ResponseCallback&& callback) {

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            try {
                database->getAllProductsAsync(

                    [respond](
                        std::vector<DatabaseProduct> products
                    ) {
                        Json::Value productList(
                            Json::arrayValue
                        );

                        for (const auto& product : products) {
                            productList.append(
                                productToJson(product)
                            );
                        }

                        Json::Value response;

                        response["success"] = true;

                        response["count"] =
                            static_cast<Json::UInt64>(
                                products.size()
                            );

                        response["products"] = productList;

                        (*respond)(
                            makeResponse(response, k200OK)
                        );
                    },

                    [respond](std::exception_ptr error) {
                        handleDatabaseError(*respond);
                    }
                );

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Get}
    );

    // Endpoint 3: Retrieve product by ID from PostgreSQL
    app().registerHandler(
        "/products/{1}",

        [](const HttpRequestPtr& req,
           ResponseCallback&& callback,
           int productId) {

            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            try {
                database->getProductByIdAsync(

                    productId,

                    [respond](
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

                        (*respond)(
                            makeResponse(response, k200OK)
                        );
                    },

                    [respond](std::exception_ptr error) {
                        handleDatabaseError(*respond);
                    }
                );

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Get}
    );

    // Endpoint 4: Create product in PostgreSQL
    app().registerHandler(
        "/products",

        [](const HttpRequestPtr& req,
           ResponseCallback&& callback) {

            auto json = req->getJsonObject();

            // Validate required fields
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
                callback(makeErrorResponse(
                    "Invalid or missing product fields",
                    k400BadRequest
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

            // Remove leading and trailing whitespace
            const auto first =
                name.find_first_not_of(" \t\r\n");

            if (first != std::string::npos) {

                const auto last =
                    name.find_last_not_of(" \t\r\n");

                name = name.substr(
                    first,
                    last - first + 1
                );

            } else {
                name.clear();
            }

            // Validate product values
            if (
                id <= 0 ||
                name.empty() ||
                name.size() > 150 ||
                name.find('\0') != std::string::npos ||
                price < 0 ||
                quantity < 0
            ) {
                callback(makeErrorResponse(
                    "Invalid product values",
                    k400BadRequest
                ));

                return;
            }

            // Preserve callback lifetime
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
                        // Duplicate product ID
                        if (!product.has_value()) {

                            (*respond)(makeErrorResponse(
                                "Product ID already exists",
                                k409Conflict
                            ));

                            return;
                        }

                        // Successful product creation
                        Json::Value response;

                        response["success"] = true;

                        response["message"] =
                            "Product created successfully";

                        response["product"] =
                            productToJson(*product);

                        auto httpResponse =
                            makeResponse(
                                response,
                                k201Created
                            );

                        httpResponse->addHeader(
                            "Location",
                            "/products/" +
                            std::to_string(product->id)
                        );

                        (*respond)(httpResponse);
                    },

                    [respond](std::exception_ptr error) {
                        handleDatabaseError(*respond);
                    }
                );

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Post}
    );

    // Endpoint 5: Place order using PostgreSQL
    app().registerHandler(
        "/orders",

        [](const HttpRequestPtr& req,
           ResponseCallback&& callback) {

            auto json = req->getJsonObject();

            // Validate request structure
            if (
                !json ||
                !json->isObject() ||
                !json->isMember("productId") ||
                !json->isMember("quantity") ||
                !(*json)["productId"].isInt() ||
                !(*json)["quantity"].isInt()
            ) {
                callback(makeErrorResponse(
                    "Invalid or missing order fields",
                    k400BadRequest
                ));

                return;
            }

            int productId =
                (*json)["productId"].asInt();

            int quantity =
                (*json)["quantity"].asInt();

            // Validate request values
            if (productId <= 0 || quantity <= 0) {

                callback(makeErrorResponse(
                    "Invalid product ID or quantity",
                    k400BadRequest
                ));

                return;
            }

            // Preserve callback lifetime
            auto respond =
                std::make_shared<ResponseCallback>(
                    std::move(callback)
                );

            try {
                database->placeOrderAsync(

                    productId,
                    quantity,

                    [respond](Json::Value result) {

                        // Successful order
                        if (result["success"].asBool()) {

                            (*respond)(makeResponse(
                                result,
                                k201Created
                            ));

                            return;
                        }

                        // Validate database error response
                        if (!result["error"].isString()) {

                            (*respond)(makeErrorResponse(
                                "Invalid database response",
                                k500InternalServerError
                            ));

                            return;
                        }

                        std::string error =
                            result["error"].asString();

                        HttpStatusCode status =
                            k500InternalServerError;

                        // Map business errors to HTTP status
                        if (
                            error == "INVALID_INPUT" ||
                            error == "AMOUNT_OVERFLOW"
                        ) {
                            status = k400BadRequest;

                        } else if (
                            error == "PRODUCT_NOT_FOUND"
                        ) {
                            status = k404NotFound;

                        } else if (
                            error == "INSUFFICIENT_STOCK"
                        ) {
                            status = k409Conflict;

                        } else {

                            (*respond)(makeErrorResponse(
                                "Unexpected order processing error",
                                k500InternalServerError
                            ));

                            return;
                        }

                        (*respond)(makeResponse(
                            result,
                            status
                        ));
                    },

                    [respond](std::exception_ptr error) {
                        handleDatabaseError(*respond);
                    }
                );

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Post}
    );

    // Endpoint 6: Retrieve persistent order history
    app().registerHandler(
        "/orders",

        [](const HttpRequestPtr& req,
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

                        response["orders"] = orders;

                        (*respond)(makeResponse(
                            response,
                            k200OK
                        ));
                    },

                    [respond](std::exception_ptr error) {
                        handleDatabaseError(*respond);
                    }
                );

            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },

        {Get}
    );

    // Endpoint 7: Retrieve all warehouses from PostgreSQL
    app().registerHandler(
        "/warehouses",
        [](const HttpRequestPtr& req, ResponseCallback&& callback) {
            auto respond = std::make_shared<ResponseCallback>(std::move(callback));
            try {
                database->getAllWarehousesAsync(
                    [respond](Json::Value warehouses) {
                        Json::Value response;
                        response["success"] = true;
                        response["count"] = static_cast<Json::UInt64>(warehouses.size());
                        response["warehouses"] = std::move(warehouses);
                        (*respond)(makeResponse(response, k200OK));
                    },
                    [respond](std::exception_ptr error) {
                        handleDatabaseError(*respond);
                    }
                );
            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },
        {Get}
    );

    // Endpoint 8: Retrieve total warehouse stock
    app().registerHandler(
        "/warehouses/stock/{1}",
        [](const HttpRequestPtr& req, ResponseCallback&& callback, int productId) {
            if (productId <= 0) {
                callback(makeErrorResponse("Invalid product ID", k400BadRequest));
                return;
            }
            auto respond = std::make_shared<ResponseCallback>(std::move(callback));
            try {
                database->getWarehouseStockAsync(
                    productId,
                    [respond, productId](long long totalStock) {
                        Json::Value response;
                        response["success"] = true;
                        response["productId"] = productId;
                        response["totalStock"] = static_cast<Json::Int64>(totalStock);
                        (*respond)(makeResponse(response, k200OK));
                    },
                    [respond](std::exception_ptr error) {
                        handleDatabaseError(*respond);
                    }
                );
            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },
        {Get}
    );

    // Endpoint 9: Read-only warehouse allocation preview
    app().registerHandler(
        "/warehouses/allocate",
        [](const HttpRequestPtr& req, ResponseCallback&& callback) {
            auto json = req->getJsonObject();
            if (!json || !json->isObject() ||
                !json->isMember("productId") ||
                !json->isMember("quantity") ||
                !(*json)["productId"].isInt() ||
                !(*json)["quantity"].isInt()) {
                callback(makeErrorResponse("Invalid or missing allocation fields", k400BadRequest));
                return;
            }
            int productId = (*json)["productId"].asInt();
            int quantity = (*json)["quantity"].asInt();
            if (productId <= 0 || quantity <= 0) {
                callback(makeErrorResponse("Invalid product ID or quantity", k400BadRequest));
                return;
            }
            auto respond = std::make_shared<ResponseCallback>(std::move(callback));
            try {
                database->previewAllocationAsync(
                    productId, quantity,
                    [respond](Json::Value result) {
                        if (result["success"].asBool()) {
                            (*respond)(makeResponse(result, k200OK));
                            return;
                        }
                        if (!result["error"].isString()) {
                            (*respond)(makeErrorResponse("Invalid database response", k500InternalServerError));
                            return;
                        }
                        const auto error = result["error"].asString();
                        HttpStatusCode status = k500InternalServerError;
                        if (error == "INVALID_INPUT") status = k400BadRequest;
                        else if (error == "PRODUCT_NOT_FOUND") status = k404NotFound;
                        else if (error == "INSUFFICIENT_STOCK") status = k409Conflict;
                        else {
                            (*respond)(makeErrorResponse("Unexpected allocation error", k500InternalServerError));
                            return;
                        }
                        (*respond)(makeResponse(result, status));
                    },
                    [respond](std::exception_ptr error) {
                        handleDatabaseError(*respond);
                    }
                );
            } catch (const std::exception&) {
                handleDatabaseError(*respond);
            }
        },
        {Post}
    );

    // Server startup information
    std::cout << "================================\n";
    std::cout << "     SCALECART API SERVER\n";
    std::cout << "================================\n";

    std::cout << "Server: http://127.0.0.1:8080\n";
    std::cout << "Storage: PostgreSQL\n";
    std::cout << "Database pool size: 4\n";
    std::cout << "HTTP worker threads: 4\n";

    std::cout << "\nActive endpoints:\n";

    std::cout << "GET /health\n";
    std::cout << "GET /products\n";
    std::cout << "GET /products/{id}\n";
    std::cout << "POST /products\n";
    std::cout << "POST /orders\n";
    std::cout << "GET /orders\n";

    std::cout << "GET /warehouses\n";
    std::cout << "GET /warehouses/stock/{id}\n";

    std::cout << "POST /warehouses/allocate (preview only)\n";

    // Start multithreaded HTTP server
    app()
        .addListener("127.0.0.1", 8080)
        .setThreadNum(4)
        .run();

    return 0;
}
