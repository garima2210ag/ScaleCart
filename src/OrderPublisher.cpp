#include "MessageQueue.h"

#include <json/json.h>
#include <iostream>
#include <stdexcept>

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr
            << "Usage: scalecart_publisher "
            << "<productId> <quantity> <idempotencyKey>\n";

        return 1;
    }

    try {
        int productId = std::stoi(argv[1]);
        int quantity = std::stoi(argv[2]);
        std::string key = argv[3];

        if (productId <= 0 ||
            quantity <= 0 ||
            key.empty() ||
            key.size() > 128) {

            throw std::runtime_error("Invalid order");
        }

        Json::Value request;

        request["productId"] = productId;
        request["quantity"] = quantity;
        request["idempotencyKey"] = key;

        Json::StreamWriterBuilder builder;
        builder["indentation"] = "";

        MessageQueue queue;

        queue.publish(
            Json::writeString(builder, request)
        );

        std::cout
            << "Order published and confirmed by RabbitMQ\n";

        return 0;

    } catch (const std::exception& error) {
        std::cerr << error.what() << std::endl;
        return 1;
    }
}