#pragma once

#include <string>
#include <cstdint>
#include <rabbitmq-c/amqp.h>

class MessageQueue {
private:
    amqp_connection_state_t connection = nullptr;

    void checkReply(amqp_rpc_reply_t reply);

public:
    MessageQueue();
    ~MessageQueue();

    MessageQueue(const MessageQueue&) = delete;
    MessageQueue& operator=(const MessageQueue&) = delete;

    void publish(const std::string& message);

    bool receive(
        std::string& message,
        uint64_t& deliveryTag
    );

    void acknowledge(uint64_t deliveryTag);

    void reject(
        uint64_t deliveryTag,
        bool requeue = false
    );
};