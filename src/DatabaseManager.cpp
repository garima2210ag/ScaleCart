
#include <utility>
#include <sstream>
#include "DatabaseManager.h"

#include <cstdlib>
#include <stdexcept>

using namespace drogon::orm;

std::string DatabaseManager::quoteConnectionValue(
    const std::string& value
) {
    std::string result = "'";

    for (char ch : value) {
        if (ch == '\'' || ch == '\\') {
            result += '\\';
        }

        result += ch;
    }

    result += "'";

    return result;
}

DatabaseManager::DatabaseManager(
    std::size_t connectionCount
) {
    const char* password =
        std::getenv("SCALECART_DB_PASSWORD");

    if (password == nullptr || *password == '\0') {
        throw std::runtime_error(
            "Database password is not configured"
        );
    }

    if (connectionCount == 0) {
        throw std::invalid_argument(
            "Connection count must be positive"
        );
    }

    std::string connectionString =
        "host=127.0.0.1 "
        "port=5433 "
        "dbname=scalecart "
        "user=scalecart_app "
        "connect_timeout=5 "
        "password=" + quoteConnectionValue(password);

    client = DbClient::newPgClient(
        connectionString,
        connectionCount
    );

    client->setTimeout(10.0);
}

// Test database connectivity
bool DatabaseManager::testConnection() const {
    auto result = client->execSqlSync(
        "SELECT 1 AS connected"
    );

    return !result.empty() &&
           result[0]["connected"].as<int>() == 1;
}

// Retrieve all products synchronously
std::vector<DatabaseProduct>
DatabaseManager::getAllProducts() const {
    auto result = client->execSqlSync(
        "SELECT p.product_id, p.name, "
        "p.price_in_paise, "
        "COALESCE(SUM(ws.quantity), 0) AS total_stock "
        "FROM products p "
        "LEFT JOIN warehouse_stock ws "
        "ON p.product_id = ws.product_id "
        "GROUP BY p.product_id, p.name, "
        "p.price_in_paise "
        "ORDER BY p.product_id"
    );

    std::vector<DatabaseProduct> products;

    products.reserve(result.size());

    for (const auto& row : result) {
        products.push_back({
            row["product_id"].as<int>(),
            row["name"].as<std::string>(),
            row["price_in_paise"].as<long long>(),
            row["total_stock"].as<long long>()
        });
    }

    return products;
}

// Retrieve a product synchronously
std::optional<DatabaseProduct>
DatabaseManager::getProductById(
    int productId
) const {
    auto result = client->execSqlSync(
        "SELECT p.product_id, p.name, "
        "p.price_in_paise, "
        "COALESCE(SUM(ws.quantity), 0) AS total_stock "
        "FROM products p "
        "LEFT JOIN warehouse_stock ws "
        "ON p.product_id = ws.product_id "
        "WHERE p.product_id = $1 "
        "GROUP BY p.product_id, p.name, "
        "p.price_in_paise",
        productId
    );

    if (result.empty()) {
        return std::nullopt;
    }

    const auto& row = result[0];

    return DatabaseProduct{
        row["product_id"].as<int>(),
        row["name"].as<std::string>(),
        row["price_in_paise"].as<long long>(),
        row["total_stock"].as<long long>()
    };
}

// Retrieve all products asynchronously
void DatabaseManager::getAllProductsAsync(
    ProductsCallback onSuccess,
    ErrorCallback onError
) const {
    client->execSqlAsync(
        "SELECT p.product_id, p.name, "
        "p.price_in_paise, "
        "COALESCE(SUM(ws.quantity), 0) AS total_stock "
        "FROM products p "
        "LEFT JOIN warehouse_stock ws "
        "ON p.product_id = ws.product_id "
        "GROUP BY p.product_id, p.name, "
        "p.price_in_paise "
        "ORDER BY p.product_id",

        [onSuccess, onError](const Result& result) {
            std::vector<DatabaseProduct> products;

            try {
                products.reserve(result.size());

                for (const auto& row : result) {
                    products.push_back({
                        row["product_id"].as<int>(),
                        row["name"].as<std::string>(),
                        row["price_in_paise"].as<long long>(),
                        row["total_stock"].as<long long>()
                    });
                }
            } catch (...) {
                onError(std::current_exception());
                return;
            }

            onSuccess(std::move(products));
        },

        [onError](const DrogonDbException& error) {
            onError(std::make_exception_ptr(
                std::runtime_error(
                    error.base().what()
                )
            ));
        }
    );
}

// Retrieve a product asynchronously
void DatabaseManager::getProductByIdAsync(
    int productId,
    ProductCallback onSuccess,
    ErrorCallback onError
) const {
    client->execSqlAsync(
        "SELECT p.product_id, p.name, "
        "p.price_in_paise, "
        "COALESCE(SUM(ws.quantity), 0) AS total_stock "
        "FROM products p "
        "LEFT JOIN warehouse_stock ws "
        "ON p.product_id = ws.product_id "
        "WHERE p.product_id = $1 "
        "GROUP BY p.product_id, p.name, "
        "p.price_in_paise",

        [onSuccess, onError](const Result& result) {
            if (result.empty()) {
                onSuccess(std::nullopt);
                return;
            }

            std::optional<DatabaseProduct> product;

            try {
                const auto& row = result[0];

                product = DatabaseProduct{
                    row["product_id"].as<int>(),
                    row["name"].as<std::string>(),
                    row["price_in_paise"].as<long long>(),
                    row["total_stock"].as<long long>()
                };
            } catch (...) {
                onError(std::current_exception());
                return;
            }

            onSuccess(std::move(product));
        },

        [onError](const DrogonDbException& error) {
            onError(std::make_exception_ptr(
                std::runtime_error(
                    error.base().what()
                )
            ));
        },

        productId
    );
}

// Create a product and its initial warehouse stock
void DatabaseManager::createProductAsync(
    int productId,
    const std::string& name,
    long long priceInPaise,
    int quantity,
    ProductCallback onSuccess,
    ErrorCallback onError
) const {
    client->execSqlAsync(

        "WITH inserted_product AS ( "

        "    INSERT INTO products "
        "    (product_id, name, price_in_paise) "

        "    VALUES ($1, $2, $3) "

        "    ON CONFLICT (product_id) DO NOTHING "

        "    RETURNING product_id, name, price_in_paise "

        "), inserted_stock AS ( "

        "    INSERT INTO warehouse_stock "
        "    (warehouse_id, product_id, quantity) "

        "    SELECT 1, product_id, $4 "
        "    FROM inserted_product "

        "    RETURNING product_id, quantity "

        ") "

        "SELECT p.product_id, p.name, "
        "p.price_in_paise, s.quantity AS total_stock "

        "FROM inserted_product p "

        "JOIN inserted_stock s "
        "ON p.product_id = s.product_id",

        [onSuccess, onError](const Result& result) {
            if (result.empty()) {
                onSuccess(std::nullopt);
                return;
            }

            std::optional<DatabaseProduct> product;

            try {
                const auto& row = result[0];

                product = DatabaseProduct{
                    row["product_id"].as<int>(),
                    row["name"].as<std::string>(),
                    row["price_in_paise"].as<long long>(),
                    row["total_stock"].as<long long>()
                };

            } catch (...) {
                onError(std::current_exception());
                return;
            }

            onSuccess(std::move(product));
        },

        [onError](const DrogonDbException& error) {
            onError(
                std::make_exception_ptr(
                    std::runtime_error(
                        error.base().what()
                    )
                )
            );
        },

        productId,
        name,
        priceInPaise,
        quantity
    );
}

// Asynchronous transactional order processing
void DatabaseManager::placeOrderAsync(
    int productId,
    int quantity,
    OrderCallback onSuccess,
    ErrorCallback onError
) const {
    client->execSqlAsync(

        "SELECT public.place_order($1, $2)::text AS result",

        [onSuccess, onError](const Result& result) {
            Json::Value response;

            try {
                if (result.empty()) {
                    throw std::runtime_error(
                        "Order function returned no result"
                    );
                }

                std::string jsonText =
                    result[0]["result"].as<std::string>();

                Json::CharReaderBuilder readerBuilder;

                std::istringstream jsonStream(jsonText);

                std::string errors;

                bool parsed = Json::parseFromStream(
                    readerBuilder,
                    jsonStream,
                    &response,
                    &errors
                );

                if (!parsed) {
                    throw std::runtime_error(
                        "Failed to parse order response"
                    );
                }

                if (!response.isObject() ||
                    !response.isMember("success") ||
                    !response["success"].isBool()) {
                    throw std::runtime_error(
                        "Invalid order response structure"
                    );
                }

            } catch (...) {
                onError(std::current_exception());
                return;
            }

            onSuccess(std::move(response));
        },

        [onError](const DrogonDbException& error) {
            onError(
                std::make_exception_ptr(
                    std::runtime_error(
                        error.base().what()
                    )
                )
            );
        },

        productId,
        quantity
    );
}

// Retrieve persistent order history asynchronously
void DatabaseManager::getAllOrdersAsync(
    OrdersCallback onSuccess,
    ErrorCallback onError
) const {
    client->execSqlAsync(

        "SELECT COALESCE( "
        "    jsonb_agg( "
        "        jsonb_build_object( "
        "            'orderId', o.order_id, "
        "            'productId', oi.product_id, "
        "            'productName', p.name, "
        "            'quantity', oi.quantity, "
        "            'unitPriceInPaise', oi.unit_price_in_paise, "
        "            'totalAmountInPaise', o.total_amount_in_paise, "
        "            'totalAmount', o.total_amount_in_paise::numeric / 100, "
        "            'status', o.status, "
        "            'createdAt', o.created_at, "
        "            'allocations', COALESCE( "
        "                (SELECT jsonb_agg( "
        "                    jsonb_build_object( "
        "                        'warehouseId', a.warehouse_id, "
        "                        'warehouseName', w.name, "
        "                        'quantity', a.allocated_quantity, "
        "                        'distanceKm', a.distance_km, "
        "                        'costScore', a.cost_score "
        "                    ) ORDER BY a.distance_km, a.warehouse_id "
        "                ) "
        "                FROM allocations a "
        "                JOIN warehouses w "
        "                ON a.warehouse_id = w.warehouse_id "
        "                WHERE a.order_item_id = oi.order_item_id), "
        "                '[]'::jsonb "
        "            ) "
        "        ) ORDER BY o.order_id DESC "
        "    ), "
        "    '[]'::jsonb "
        ")::text AS result "
        "FROM orders o "
        "JOIN order_items oi "
        "ON o.order_id = oi.order_id "
        "JOIN products p "
        "ON oi.product_id = p.product_id",

        [onSuccess, onError](const Result& result) {

            Json::Value orders;

            try {
                if (result.empty()) {
                    throw std::runtime_error(
                        "Order history query returned no result"
                    );
                }

                std::string jsonText =
                    result[0]["result"].as<std::string>();

                Json::CharReaderBuilder readerBuilder;

                std::istringstream jsonStream(jsonText);

                std::string errors;

                bool parsed = Json::parseFromStream(
                    readerBuilder,
                    jsonStream,
                    &orders,
                    &errors
                );

                if (!parsed || !orders.isArray()) {
                    throw std::runtime_error(
                        "Failed to parse order history"
                    );
                }

            } catch (...) {
                onError(std::current_exception());
                return;
            }

            onSuccess(std::move(orders));
        },

        [onError](const DrogonDbException& error) {
            onError(
                std::make_exception_ptr(
                    std::runtime_error(
                        error.base().what()
                    )
                )
            );
        }
    );
}



// Retrieve all warehouses and their inventory asynchronously
void DatabaseManager::getAllWarehousesAsync(
    WarehousesCallback onSuccess,
    ErrorCallback onError
) const {
    client->execSqlAsync(

        "SELECT COALESCE( "
        "    jsonb_agg( "
        "        jsonb_build_object( "
        "            'warehouseId', w.warehouse_id, "
        "            'name', w.name, "
        "            'distanceKm', w.distance_km, "
        "            'stock', COALESCE( "
        "                (SELECT jsonb_agg( "
        "                    jsonb_build_object( "
        "                        'productId', ws.product_id, "
        "                        'quantity', ws.quantity "
        "                    ) ORDER BY ws.product_id "
        "                ) "
        "                FROM warehouse_stock ws "
        "                WHERE ws.warehouse_id = w.warehouse_id), "
        "                '[]'::jsonb "
        "            ) "
        "        ) ORDER BY w.warehouse_id "
        "    ), "
        "    '[]'::jsonb "
        ")::text AS result "
        "FROM warehouses w",

        [onSuccess, onError](const Result& result) {

            Json::Value warehouses;

            try {
                if (result.empty()) {
                    throw std::runtime_error(
                        "Warehouse query returned no result"
                    );
                }

                std::string jsonText =
                    result[0]["result"].as<std::string>();

                Json::CharReaderBuilder readerBuilder;

                std::istringstream jsonStream(jsonText);

                std::string errors;

                bool parsed = Json::parseFromStream(
                    readerBuilder,
                    jsonStream,
                    &warehouses,
                    &errors
                );

                if (!parsed || !warehouses.isArray()) {
                    throw std::runtime_error(
                        "Failed to parse warehouse data"
                    );
                }

            } catch (...) {
                onError(std::current_exception());
                return;
            }

            onSuccess(std::move(warehouses));
        },

        [onError](const DrogonDbException& error) {
            onError(
                std::make_exception_ptr(
                    std::runtime_error(
                        error.base().what()
                    )
                )
            );
        }
    );
}


// Retrieve total product stock across all warehouses
void DatabaseManager::getWarehouseStockAsync(
    int productId,
    WarehouseStockCallback onSuccess,
    ErrorCallback onError
) const {
    client->execSqlAsync(

        "SELECT COALESCE(SUM(quantity), 0) AS total_stock "
        "FROM warehouse_stock "
        "WHERE product_id = $1",

        [onSuccess, onError](const Result& result) {

            long long totalStock = 0;

            try {
                if (result.empty()) {
                    throw std::runtime_error(
                        "Stock query returned no result"
                    );
                }

                totalStock =
                    result[0]["total_stock"].as<long long>();

            } catch (...) {
                onError(std::current_exception());
                return;
            }

            onSuccess(totalStock);
        },

        [onError](const DrogonDbException& error) {
            onError(
                std::make_exception_ptr(
                    std::runtime_error(
                        error.base().what()
                    )
                )
            );
        },

        productId
    );
}



// Preview optimal warehouse allocation without modifying stock
void DatabaseManager::previewAllocationAsync(
    int productId,
    int quantity,
    AllocationCallback onSuccess,
    ErrorCallback onError
) const {

    // Validate input
    if (productId <= 0 || quantity <= 0) {

        Json::Value response;

        response["success"] = false;
        response["error"] = "INVALID_INPUT";
        response["message"] = "Invalid product ID or quantity";

        onSuccess(std::move(response));
        return;
    }

    client->execSqlAsync(

        "SELECT p.product_id, "
        "       w.warehouse_id, "
        "       w.name AS warehouse_name, "
        "       w.distance_km, "
        "       ws.quantity "
        "FROM products p "
        "LEFT JOIN warehouse_stock ws "
        "ON p.product_id = ws.product_id "
        "LEFT JOIN warehouses w "
        "ON ws.warehouse_id = w.warehouse_id "
        "WHERE p.product_id = $1 "
        "ORDER BY w.distance_km ASC, "
        "         w.warehouse_id ASC",

        [productId, quantity, onSuccess, onError]
        (const Result& result) {

            Json::Value response;

            try {

                // Check whether product exists
                if (result.empty()) {

                    response["success"] = false;

                    response["error"] =
                        "PRODUCT_NOT_FOUND";

                    response["message"] =
                        "Product not found";

                } else {

                    // Calculate total available stock
                    long long totalStock = 0;

                    for (const auto& row : result) {

                        if (!row["quantity"].isNull()) {

                            totalStock +=
                                row["quantity"].as<long long>();
                        }
                    }

                    // Reject insufficient inventory
                    if (totalStock < quantity) {

                        response["success"] = false;

                        response["error"] =
                            "INSUFFICIENT_STOCK";

                        response["message"] =
                            "Insufficient inventory";

                        response["availableStock"] =
                            static_cast<Json::Int64>(
                                totalStock
                            );

                    } else {

                        int remaining = quantity;

                        long long totalCostScore = 0;

                        Json::Value allocations(
                            Json::arrayValue
                        );

                        // Greedy allocation:
                        // prioritize nearest warehouses
                        for (const auto& row : result) {

                            if (remaining == 0) {
                                break;
                            }

                            if (
                                row["warehouse_id"].isNull() ||
                                row["quantity"].isNull()
                            ) {
                                continue;
                            }

                            int available =
                                row["quantity"].as<int>();

                            if (available <= 0) {
                                continue;
                            }

                            int allocated =
                                remaining < available
                                ? remaining
                                : available;

                            int distance =
                                row["distance_km"].as<int>();

                            long long costScore =
                                static_cast<long long>(
                                    allocated
                                ) * distance;

                            Json::Value allocation;

                            allocation["warehouseId"] =
                                row["warehouse_id"].as<int>();

                            allocation["warehouseName"] =
                                row["warehouse_name"]
                                    .as<std::string>();

                            allocation["quantity"] =
                                allocated;

                            allocation["distanceKm"] =
                                distance;

                            allocation["costScore"] =
                                static_cast<Json::Int64>(
                                    costScore
                                );

                            allocations.append(allocation);

                            remaining -= allocated;

                            totalCostScore += costScore;
                        }

                        if (remaining != 0) {

                            throw std::runtime_error(
                                "Incomplete allocation preview"
                            );
                        }

                        // Construct successful response
                        response["success"] = true;

                        response["previewOnly"] = true;

                        response["message"] =
                            "Allocation preview generated successfully";

                        response["productId"] =
                            productId;

                        response["requestedQuantity"] =
                            quantity;

                        response["allocatedQuantity"] =
                            quantity - remaining;

                        response["warehousesUsed"] =
                            static_cast<Json::UInt64>(
                                allocations.size()
                            );

                        response["totalCostScore"] =
                            static_cast<Json::Int64>(
                                totalCostScore
                            );

                        response["costUnit"] =
                            "unit-km";

                        response["availableStock"] =
                            static_cast<Json::Int64>(
                                totalStock
                            );

                        response["projectedRemainingStock"] =
                            static_cast<Json::Int64>(
                                totalStock - quantity
                            );

                        response["allocations"] =
                            std::move(allocations);
                    }
                }

            } catch (...) {

                onError(std::current_exception());
                return;
            }

            onSuccess(std::move(response));
        },

        [onError](const DrogonDbException& error) {

            onError(
                std::make_exception_ptr(
                    std::runtime_error(
                        error.base().what()
                    )
                )
            );
        },

        productId
    );
}
