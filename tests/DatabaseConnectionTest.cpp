
#include <drogon/orm/DbClient.h>
#include <iostream>
#include <cstdlib>
#include <string>
#include <stdexcept>

using namespace drogon::orm;

// Escape values used in PostgreSQL connection strings.
std::string quoteConnectionValue(const std::string& value) {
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

int main() {
    std::cout << "================================\n";
    std::cout << " SCALECART DATABASE CONNECTION\n";
    std::cout << "================================\n";

    const char* password = std::getenv("SCALECART_DB_PASSWORD");

    if (password == nullptr || *password == '\0') {
        std::cerr << "Database password is not configured.\n";
        return 1;
    }

    try {
        std::string connectionString =
            "host=127.0.0.1 "
            "port=5433 "
            "dbname=scalecart "
            "user=scalecart_app "
            "connect_timeout=5 "
            "password=" + quoteConnectionValue(password);

        auto client = DbClient::newPgClient(
            connectionString,
            1
        );

        client->setTimeout(10.0);

        auto result = client->execSqlSync(
            "SELECT current_database() AS database_name, "
            "current_user AS username"
        );

        std::cout << "\nDatabase connection successful!\n";

        for (const auto& row : result) {
            std::cout << "Database: "
                      << row["database_name"].as<std::string>()
                      << "\n";

            std::cout << "User: "
                      << row["username"].as<std::string>()
                      << "\n";
        }

        auto products = client->execSqlSync(
            "SELECT product_id, name, price_in_paise "
            "FROM products ORDER BY product_id"
        );

        std::cout << "\n===== DATABASE PRODUCTS =====\n";

        for (const auto& row : products) {
            std::cout << "ID: "
                      << row["product_id"].as<int>()
                      << " | Name: "
                      << row["name"].as<std::string>()
                      << " | Price: "
                      << row["price_in_paise"].as<long long>()
                      << " paise\n";
        }

        std::cout << "\nProducts retrieved: "
                  << products.size() << "\n";

        std::cout << "\nDATABASE CONNECTION TEST PASSED\n";

        return 0;

    } catch (const std::exception&) {
        std::cerr << "\nDatabase connection or query failed.\n";
        std::cerr << "Check credentials and database availability.\n";
        return 1;
    }
}
