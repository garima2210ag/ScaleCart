#pragma once

#include <drogon/nosql/RedisClient.h>
#include <json/json.h>

#include <atomic>
#include <functional>
#include <optional>
#include <string>

class CacheManager {

private:
    drogon::nosql::RedisClientPtr client;

    std::atomic<long long> hits{0};
    std::atomic<long long> misses{0};
    std::atomic<long long> errors{0};

public:
    using GetCallback =
        std::function<void(std::optional<Json::Value>)>;

    using CompletionCallback =
        std::function<void()>;

    CacheManager();

    void get(
        const std::string& key,
        GetCallback callback
    );

    void set(
        const std::string& key,
        const Json::Value& value,
        int ttlSeconds = 30
    );

    void invalidateProducts(
        int productId,
        CompletionCallback callback
    );

    Json::Value getStats() const;

    static std::string productKey(int productId);

    static std::string productsKey();
};