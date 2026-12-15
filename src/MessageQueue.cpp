#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/time.h>
#endif
#include "Config.h"

#include "MessageQueue.h"

#if __has_include(<rabbitmq-c/tcp_socket.h>)
#include <rabbitmq-c/tcp_socket.h>
#include <rabbitmq-c/framing.h>
#else
#include <amqp_tcp_socket.h>
#include <amqp_framing.h>
#endif
#include <stdexcept>

namespace {
    constexpr int CHANNEL = 1;
    constexpr const char* QUEUE = "scalecart.orders";
    constexpr const char* DLQ = "scalecart.orders.dlq";
    constexpr const char* DLX = "scalecart.dlx";
}

void MessageQueue::checkReply(amqp_rpc_reply_t reply) {
    if (reply.reply_type != AMQP_RESPONSE_NORMAL) {
        throw std::runtime_error("RabbitMQ RPC failed");
    }
}

MessageQueue::MessageQueue() {
    connection = amqp_new_connection();

    if (!connection) {
        throw std::runtime_error(
            "RabbitMQ connection allocation failed"
        );
    }

    try {
        auto* socket = amqp_tcp_socket_new(connection);

        if (!socket) {
            throw std::runtime_error(
                "RabbitMQ socket creation failed"
            );
        }

        timeval timeout{5, 0};

        if (amqp_socket_open_noblock(
                socket, Config::get("RABBITMQ_HOST", "127.0.0.1").c_str(), Config::getInt("RABBITMQ_PORT", 5672), &timeout
            ) != AMQP_STATUS_OK) {
            throw std::runtime_error(
                "Cannot connect to RabbitMQ"
            );
        }

        checkReply(amqp_login(
            connection,
            "/",
            0,
            131072,
            30,
            AMQP_SASL_METHOD_PLAIN,
            Config::get("RABBITMQ_USER", "guest").c_str(),
            Config::get("RABBITMQ_PASSWORD", "guest").c_str()
        ));

        amqp_channel_open(connection, CHANNEL);
        checkReply(amqp_get_rpc_reply(connection));

        // Durable dead-letter exchange
        amqp_exchange_declare(
            connection,
            CHANNEL,
            amqp_cstring_bytes(DLX),
            amqp_cstring_bytes("direct"),
            0, 1, 0, 0,
            amqp_empty_table
        );

        checkReply(amqp_get_rpc_reply(connection));

        // Durable dead-letter queue
        amqp_queue_declare(
            connection,
            CHANNEL,
            amqp_cstring_bytes(DLQ),
            0, 1, 0, 0,
            amqp_empty_table
        );

        checkReply(amqp_get_rpc_reply(connection));

        amqp_queue_bind(
            connection,
            CHANNEL,
            amqp_cstring_bytes(DLQ),
            amqp_cstring_bytes(DLX),
            amqp_cstring_bytes(DLQ),
            amqp_empty_table
        );

        checkReply(amqp_get_rpc_reply(connection));

        // Configure dead-letter routing
        amqp_table_entry_t arguments[2]{};

        arguments[0].key =
            amqp_cstring_bytes("x-dead-letter-exchange");

        arguments[0].value.kind = AMQP_FIELD_KIND_UTF8;
        arguments[0].value.value.bytes =
            amqp_cstring_bytes(DLX);

        arguments[1].key =
            amqp_cstring_bytes("x-dead-letter-routing-key");

        arguments[1].value.kind = AMQP_FIELD_KIND_UTF8;
        arguments[1].value.value.bytes =
            amqp_cstring_bytes(DLQ);

        amqp_table_t table;
        table.num_entries = 2;
        table.entries = arguments;

        // Durable order queue
        amqp_queue_declare(
            connection,
            CHANNEL,
            amqp_cstring_bytes(QUEUE),
            0, 1, 0, 0,
            table
        );

        checkReply(amqp_get_rpc_reply(connection));

        // Enable publisher confirmations
        amqp_confirm_select(connection, CHANNEL);
        checkReply(amqp_get_rpc_reply(connection));

    } catch (...) {
        amqp_destroy_connection(connection);
        connection = nullptr;
        throw;
    }
}

MessageQueue::~MessageQueue() {
    if (connection) {
        amqp_destroy_connection(connection);
    }
}

void MessageQueue::publish(
    const std::string& message
) {
    amqp_basic_properties_t properties{};

    properties._flags =
        AMQP_BASIC_CONTENT_TYPE_FLAG |
        AMQP_BASIC_DELIVERY_MODE_FLAG;

    properties.content_type =
        amqp_cstring_bytes("application/json");

    properties.delivery_mode = 2;

    amqp_bytes_t body{
        message.size(),
        const_cast<char*>(message.data())
    };

    int status = amqp_basic_publish(
        connection,
        CHANNEL,
        amqp_empty_bytes,
        amqp_cstring_bytes(QUEUE),
        0,
        0,
        &properties,
        body
    );

    if (status != AMQP_STATUS_OK) {
        throw std::runtime_error(
            "Message publishing failed"
        );
    }

    amqp_frame_t frame;
    timeval timeout{5, 0};

    while (true) {
        status = amqp_simple_wait_frame_noblock(
            connection,
            &frame,
            &timeout
        );

        if (status != AMQP_STATUS_OK) {
            throw std::runtime_error(
                "Publisher confirmation unavailable"
            );
        }

        if (frame.frame_type != AMQP_FRAME_METHOD) {
            continue;
        }

        if (frame.payload.method.id == AMQP_BASIC_ACK_METHOD) {
            return;
        }

        if (frame.payload.method.id == AMQP_BASIC_NACK_METHOD ||
            frame.payload.method.id == AMQP_CHANNEL_CLOSE_METHOD ||
            frame.payload.method.id == AMQP_CONNECTION_CLOSE_METHOD) {

            throw std::runtime_error(
                "RabbitMQ rejected the publication"
            );
        }
    }
}

bool MessageQueue::receive(
    std::string& message,
    uint64_t& deliveryTag
) {
    amqp_maybe_release_buffers(connection);

    auto reply = amqp_basic_get(
        connection,
        CHANNEL,
        amqp_cstring_bytes(QUEUE),
        0
    );

    checkReply(reply);

    if (reply.reply.id == AMQP_BASIC_GET_EMPTY_METHOD) {
        return false;
    }

    if (reply.reply.id != AMQP_BASIC_GET_OK_METHOD) {
        throw std::runtime_error(
            "Unexpected RabbitMQ response"
        );
    }

    auto* result =
        static_cast<amqp_basic_get_ok_t*>(
            reply.reply.decoded
        );

    deliveryTag = result->delivery_tag;

    amqp_message_t incoming{};

    checkReply(amqp_read_message(
        connection,
        CHANNEL,
        &incoming,
        0
    ));

    message.assign(
        static_cast<const char*>(incoming.body.bytes),
        incoming.body.len
    );

    amqp_destroy_message(&incoming);

    return true;
}

void MessageQueue::acknowledge(uint64_t deliveryTag) {
    if (amqp_basic_ack(
            connection, CHANNEL, deliveryTag, 0
        ) != AMQP_STATUS_OK) {

        throw std::runtime_error(
            "Message acknowledgement failed"
        );
    }
}

void MessageQueue::reject(
    uint64_t deliveryTag,
    bool requeue
) {
    if (amqp_basic_reject(
            connection,
            CHANNEL,
            deliveryTag,
            requeue ? 1 : 0
        ) != AMQP_STATUS_OK) {

        throw std::runtime_error(
            "Message rejection failed"
        );
    }
}
