
cmake_minimum_required(VERSION 3.16)

project(ScaleCart LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)
find_package(Drogon CONFIG REQUIRED)

# Core business logic library

add_library(scalecart_core
    src/Inventory.cpp
    src/WarehouseManager.cpp
)

target_include_directories(scalecart_core PUBLIC
    include
)

target_link_libraries(scalecart_core PUBLIC
    Threads::Threads
)

# Main application

add_executable(scalecart
    src/main.cpp
    src/Simulation.cpp
    src/WarehouseSimulation.cpp
)

target_link_libraries(scalecart PRIVATE
    scalecart_core
)

# Enable automated testing

enable_testing()

# Inventory tests

add_executable(inventory_tests
    tests/InventoryTests.cpp
)

target_link_libraries(inventory_tests PRIVATE
    scalecart_core
)

add_test(
    NAME InventoryTests
    COMMAND inventory_tests
)

# Warehouse tests

add_executable(warehouse_tests
    tests/WarehouseTests.cpp
)

target_link_libraries(warehouse_tests PRIVATE
    scalecart_core
)

add_test(
    NAME WarehouseTests
    COMMAND warehouse_tests
)

set_tests_properties(
    InventoryTests WarehouseTests
    PROPERTIES TIMEOUT 30
)

# ScaleCart Database Access Layer

add_library(scalecart_database
    src/DatabaseManager.cpp
)

target_include_directories(scalecart_database PUBLIC
    include
)

target_link_libraries(scalecart_database PUBLIC
    Drogon::Drogon
)

# ScaleCart REST API Server

add_executable(scalecart_api
    src/ApiServer.cpp
)

target_link_libraries(scalecart_api PRIVATE
    scalecart_core
    scalecart_database
    Drogon::Drogon
)

# PostgreSQL Database Connection Test

add_executable(database_connection_test
    tests/DatabaseConnectionTest.cpp
)

target_link_libraries(database_connection_test PRIVATE
    Drogon::Drogon
)

# Database Access Layer Integration Tests

add_executable(database_manager_tests
    tests/DatabaseManagerTests.cpp
)

target_link_libraries(database_manager_tests PRIVATE
    scalecart_database
)

# Asynchronous Database Integration Tests

add_executable(async_database_tests
    tests/AsyncDatabaseTests.cpp
)

target_link_libraries(async_database_tests PRIVATE
    scalecart_database
)
