#include "Config.h"
#include "CacheManager.h"

#include <sstream>
#include <utility>

using namespace drogon::nosql;

CacheManager::CacheManager() {

    const std::string redisHost =
        Config::get("REDIS_HOST", "127.0.0.1");

    const std::string redisIP =
        Config::resolveIPv4(redisHost);

    const int redisPort =
        Config::getInt("REDIS_PORT", 6380);

    client = RedisClient::newRedisClient(
        trantor::InetAddress(redisIP, redisPort),
        4
    );

    client->setTimeout(0.5);
}

// Retrieve cached JSON
void CacheManager::get(
    const std::string& key,
    GetCallback callback
) {
    client->execCommandAsync(

        [this, callback](const RedisResult& result) {

            std::optional<Json::Value> cached;

            try {
                if (!result.isNil()) {

                    Json::Value value;
                    Json::CharReaderBuilder builder;

                    std::istringstream stream(
                        result.asString()
                    );

                    std::string parseErrors;

                    if (Json::parseFromStream(
                            builder,
                            stream,
                            &value,
                            &parseErrors
                        ) && value.isObject()) {

                        cached = std::move(value);

                    } else {
                        ++errors;
                    }
                }

            } catch (...) {
                ++errors;
            }

            if (cached.has_value()) {
                ++hits;
            } else {
                ++misses;
            }

            callback(std::move(cached));
        },

        [this, callback](const RedisException&) {
            ++errors;
            ++misses;

            // Fall back to PostgreSQL
            callback(std::nullopt);
        },

        "GET %s",
        key.c_str()
    );
}

// Store JSON with automatic expiration
void CacheManager::set(
    const std::string& key,
    const Json::Value& value,
    int ttlSeconds
) {
    Json::StreamWriterBuilder builder;

    builder["indentation"] = "";

    const std::string serialized =
        Json::writeString(builder, value);

    client->execCommandAsync(

        [](const RedisResult&) {
            // Cache populated successfully
        },

        [this](const RedisException&) {
            ++errors;
        },

        "SET %s %s EX %d",
        key.c_str(),
        serialized.c_str(),
        ttlSeconds
    );
}

// Invalidate product and product-list caches
void CacheManager::invalidateProducts(
    int productId,
    CompletionCallback callback
) {
    const std::string individualKey =
        productKey(productId);

    const std::string allProductsKey =
        productsKey();

    client->execCommandAsync(

        [callback](const RedisResult&) {
            callback();
        },

        [this, callback](const RedisException&) {
            ++errors;

            // Redis failure must not undo a database order
            callback();
        },

        "DEL %s %s",
        individualKey.c_str(),
        allProductsKey.c_str()
    );
}

// Cache monitoring statistics
Json::Value CacheManager::getStats() const {

    const long long hitCount = hits.load();
    const long long missCount = misses.load();
    const long long total = hitCount + missCount;

    Json::Value response;

    response["success"] = true;

    response["hits"] =
        static_cast<Json::Int64>(hitCount);

    response["misses"] =
        static_cast<Json::Int64>(missCount);

    response["errors"] =
        static_cast<Json::Int64>(errors.load());

    response["totalLookups"] =
        static_cast<Json::Int64>(total);

    response["hitRatePercent"] =
        total > 0
        ? 100.0 * hitCount / total
        : 0.0;

    response["ttlSeconds"] = 30;

    return response;
}

std::string CacheManager::productKey(int productId) {
    return "scalecart:cache:product:"
        + std::to_string(productId);
}

std::string CacheManager::productsKey() {
    return "scalecart:cache:products";
}