#include "MessageQueue.h"
#include "DatabaseManager.h"
#include "CacheManager.h"

#include <iostream>
#include <thread>
#include <chrono>
#include <future>
#include <sstream>
#include <memory>
#include <stdexcept>

using namespace std::chrono_literals;

int main() {
    try {
        DatabaseManager database(4);

        if (!database.testConnection()) {
            throw std::runtime_error(
                "PostgreSQL unavailable"
            );
        }

        CacheManager cache;

        std::cout << "================================\n";
        std::cout << "    SCALECART ORDER WORKER\n";
        std::cout << "================================\n";
        std::cout << "PostgreSQL connected\n";
        std::cout << "Waiting for RabbitMQ orders...\n";

        while (true) {
            try {
                MessageQueue queue;

                while (true) {
                    std::string message;
                    uint64_t deliveryTag = 0;

                    if (!queue.receive(
                            message, deliveryTag
                        )) {
                        std::this_thread::sleep_for(200ms);
                        continue;
                    }

                    Json::Value request;
                    Json::CharReaderBuilder builder;
                    std::string errors;
                    std::istringstream stream(message);

                    bool valid = Json::parseFromStream(
                        builder,
                        stream,
                        &request,
                        &errors
                    );

                    if (!valid ||
                        !request.isObject() ||
                        !request["productId"].isInt() ||
                        !request["quantity"].isInt() ||
                        !request["idempotencyKey"].isString()) {

                        queue.reject(deliveryTag);
                        std::cout << "Invalid message -> DLQ\n";
                        continue;
                    }

                    int productId =
                        request["productId"].asInt();

                    int quantity =
                        request["quantity"].asInt();

                    std::string key =
                        request["idempotencyKey"].asString();

                    if (productId <= 0 ||
                        quantity <= 0 ||
                        key.empty() ||
                        key.size() > 128 ||
                        key.find_first_not_of(
                            " "
                        ) == std::string::npos) {

                        queue.reject(deliveryTag);
                        continue;
                    }

                    bool completed = false;

                    // Maximum three processing attempts
                    for (int attempt = 1;
                         attempt <= 3;
                         ++attempt) {

                        try {
                            auto promise =
                                std::make_shared<
                                    std::promise<Json::Value>
                                >();

                            auto future =
                                promise->get_future();

                            database.placeOrderIdempotentAsync(
                                key,
                                productId,
                                quantity,

                                [promise](Json::Value result) {
                                    promise->set_value(
                                        std::move(result)
                                    );
                                },

                                [promise](
                                    std::exception_ptr error
                                ) {
                                    promise->set_exception(error);
                                }
                            );

                            if (future.wait_for(15s) !=
                                std::future_status::ready) {

                                throw std::runtime_error(
                                    "Database timeout"
                                );
                            }

                            Json::Value result = future.get();

                            if (result["success"].asBool()) {
                                auto invalidated =
                                    std::make_shared<
                                        std::promise<void>
                                    >();

                                auto invalidationFuture =
                                    invalidated->get_future();

                                cache.invalidateProducts(
                                    productId,
                                    [invalidated]() {
                                        invalidated->set_value();
                                    }
                                );

                                invalidationFuture.wait_for(2s);

                                std::cout
                                    << "Order processed: "
                                    << result["order"]["orderId"]
                                           .asInt64()
                                    << " | Replay: "
                                    << result.get(
                                        "idempotentReplay",
                                        false
                                    ).asBool()
                                    << std::endl;
                            } else {
                                std::cout
                                    << "Business rejection: "
                                    << result.get(
                                        "error", "UNKNOWN"
                                    ).asString()
                                    << std::endl;
                            }

                            completed = true;
                            break;

                        } catch (const std::exception& error) {
                            std::cerr
                                << "Attempt " << attempt
                                << " failed: "
                                << error.what()
                                << std::endl;

                            if (attempt < 3) {
                                std::this_thread::sleep_for(
                                    std::chrono::seconds(attempt)
                                );
                            }
                        }
                    }

                    if (completed) {
                        queue.acknowledge(deliveryTag);
                    } else {
                        queue.reject(deliveryTag);
                        std::cout
                            << "Retries exhausted -> DLQ\n";
                    }
                }

            } catch (const std::exception& error) {
                std::cerr
                    << "RabbitMQ disconnected: "
                    << error.what()
                    << "\nReconnecting in 3 seconds...\n";

                std::this_thread::sleep_for(3s);
            }
        }

    } catch (const std::exception& error) {
        std::cerr << error.what() << std::endl;
        return 1;
    }
}