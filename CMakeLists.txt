cmake_minimum_required(VERSION 3.16)

project(ScaleCart LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

# Core business logic library

add_library(scalecart_core
    src/Inventory.cpp
    src/WarehouseManager.cpp
)

target_include_directories(scalecart_core PUBLIC include)

target_link_libraries(
    scalecart_core PUBLIC Threads::Threads
)

# Main application

add_executable(scalecart
    src/main.cpp
    src/Simulation.cpp
    src/WarehouseSimulation.cpp
)

target_link_libraries(
    scalecart PRIVATE scalecart_core
)

# Enable automated testing

enable_testing()

# Inventory tests

add_executable(inventory_tests
    tests/InventoryTests.cpp
)

target_link_libraries(
    inventory_tests PRIVATE scalecart_core
)

add_test(
    NAME InventoryTests
    COMMAND inventory_tests
)

# Warehouse tests

add_executable(warehouse_tests
    tests/WarehouseTests.cpp
)

target_link_libraries(
    warehouse_tests PRIVATE scalecart_core
)

add_test(
    NAME WarehouseTests
    COMMAND warehouse_tests
)

set_tests_properties(
    InventoryTests WarehouseTests
    PROPERTIES TIMEOUT 30
)
# ScaleCart REST API Server

find_package(Drogon CONFIG REQUIRED)

add_executable(scalecart_api
    src/ApiServer.cpp
)

target_link_libraries(scalecart_api PRIVATE
    scalecart_core
    Drogon::Drogon
)