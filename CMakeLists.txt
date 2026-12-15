cmake_minimum_required(VERSION 3.16)

project(ScaleCart LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)
find_package(Drogon CONFIG REQUIRED)

find_path(RABBITMQ_INCLUDE_DIR
    NAMES amqp.h
    HINTS "C:/msys64/ucrt64/include"
    REQUIRED
)

find_library(RABBITMQ_LIBRARY
    NAMES rabbitmq.dll rabbitmq
    HINTS "C:/msys64/ucrt64/lib"
    REQUIRED
)

# Core business logic

add_library(scalecart_core
    src/Inventory.cpp
    src/WarehouseManager.cpp
)

target_include_directories(scalecart_core PUBLIC include)

target_link_libraries(scalecart_core PUBLIC
    Threads::Threads
)

# CLI application

add_executable(scalecart
    src/main.cpp
    src/Simulation.cpp
    src/WarehouseSimulation.cpp
)

target_link_libraries(scalecart PRIVATE scalecart_core)

# Automated tests

enable_testing()

add_executable(inventory_tests
    tests/InventoryTests.cpp
)

target_link_libraries(inventory_tests PRIVATE
    scalecart_core
)

add_test(NAME InventoryTests COMMAND inventory_tests)

add_executable(warehouse_tests
    tests/WarehouseTests.cpp
)

target_link_libraries(warehouse_tests PRIVATE
    scalecart_core
)

add_test(NAME WarehouseTests COMMAND warehouse_tests)

set_tests_properties(
    InventoryTests WarehouseTests
    PROPERTIES TIMEOUT 30
)

# PostgreSQL

add_library(scalecart_database
    src/DatabaseManager.cpp
)

target_include_directories(scalecart_database PUBLIC include)

target_link_libraries(scalecart_database PUBLIC
    Drogon::Drogon
)

# Redis

add_library(scalecart_cache
    src/CacheManager.cpp
)

target_include_directories(scalecart_cache PUBLIC include)

target_link_libraries(scalecart_cache PUBLIC
    Drogon::Drogon
)

# RabbitMQ

add_library(scalecart_queue
    src/MessageQueue.cpp
)

target_include_directories(scalecart_queue PUBLIC
    include
    ${RABBITMQ_INCLUDE_DIR}
)

target_link_libraries(scalecart_queue PUBLIC
    ${RABBITMQ_LIBRARY}
)

# REST API

add_executable(scalecart_api
    src/ApiServer.cpp
)

target_link_libraries(scalecart_api PRIVATE
    scalecart_core
    scalecart_database
    scalecart_cache
    scalecart_queue
    Drogon::Drogon
)

# Independent asynchronous worker

add_executable(scalecart_worker
    src/OrderWorker.cpp
)

target_link_libraries(scalecart_worker PRIVATE
    scalecart_database
    scalecart_cache
    scalecart_queue
    Drogon::Drogon
    Threads::Threads
)

# RabbitMQ test publisher

add_executable(scalecart_publisher
    src/OrderPublisher.cpp
)

target_link_libraries(scalecart_publisher PRIVATE
    scalecart_queue
    Drogon::Drogon
)

# Database tests

add_executable(database_connection_test
    tests/DatabaseConnectionTest.cpp
)

target_link_libraries(database_connection_test PRIVATE
    Drogon::Drogon
)

add_executable(database_manager_tests
    tests/DatabaseManagerTests.cpp
)

target_link_libraries(database_manager_tests PRIVATE
    scalecart_database
)

add_executable(async_database_tests
    tests/AsyncDatabaseTests.cpp
)

target_link_libraries(async_database_tests PRIVATE
    scalecart_database
)