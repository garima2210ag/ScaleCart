# ScaleCart

A high-performance, concurrent inventory and order
management backend built using C++17, Drogon and PostgreSQL.

ScaleCart focuses on inventory consistency, concurrent
order processing, transactional reliability and optimized
multi-warehouse fulfillment.

## Project Highlights

- 6,000 competing HTTP order requests tested
- Zero observed inventory overselling
- 600 successfully persisted benchmark orders
- 90/90 PostgreSQL stress test validation checks passed
- Peak PostgreSQL API throughput of 446.97 requests/sec
- 70.83% simulated warehouse fulfillment cost reduction
- 9 REST API endpoints
- ACID-compliant order transactions
- Asynchronous database operations and connection pooling

## Technology Stack

| Component | Technology |
|---|---|
| Programming Language | C++17 |
| Web Framework | Drogon |
| Database | PostgreSQL 16 |
| Data Structures | C++ STL |
| Concurrency | Threads, Mutexes, Atomics |
| Database Concurrency | Row-Level Locking |
| Build System | CMake, Ninja |
| Automated Testing | CTest |
| HTTP Stress Testing | Python |
| Containerization | Docker (PostgreSQL) |
| Version Control | Git |

## System Architecture

```text
                Concurrent HTTP Clients
                          |
                          v
                Drogon REST API Server
                 (4 Worker Threads)
                          |
                          v
              Asynchronous Data Access Layer
                          |
                          v
              PostgreSQL Connection Pool
                   (4 Connections)
                          |
                          v
                   PostgreSQL Database
                          |
         +----------------+----------------+
         |                |                |
      Products         Orders         Warehouses
         |                |                |
         |           Order Items      Warehouse Stock
         |                |
         +----------- Allocations
```

The REST API uses asynchronous database operations
to avoid blocking HTTP worker threads while waiting
for database query results.

The reusable C++ core library also provides standalone
inventory management, warehouse allocation, simulation
and automated regression testing.

## Implemented Features

### Inventory Management

- Object-oriented inventory management
- Hash-based product indexing in the in-memory core
- Persistent product storage
- Product creation and retrieval
- Aggregate inventory across multiple warehouses
- Duplicate product prevention
- Input validation
- Integer-based monetary calculations using paise

### Concurrent Order Processing

- Multithreaded HTTP request processing
- Thread-safe inventory operations
- Mutex-based synchronization in the in-memory core
- PostgreSQL row-level locking
- Persistent order history
- Database-generated unique order IDs
- Inventory overselling prevention
- Inventory conservation validation

### Database Transaction Management

Order placement is implemented using a PostgreSQL
transactional function.

The order processing workflow:

1. Validate product ID and requested quantity.
2. Retrieve product information.
3. Lock relevant warehouse inventory rows.
4. Verify available inventory.
5. Calculate the warehouse allocation plan.
6. Create the order and order item.
7. Deduct inventory from selected warehouses.
8. Persist warehouse allocation records.
9. Complete the atomic database operation.

If a database operation fails, its changes are rolled
back to prevent partially completed orders.

Transaction testing includes:

- Successful order placement
- Insufficient inventory rejection
- Invalid product rejection
- Concurrent transaction contention
- Explicit transaction rollback
- Forced database constraint failure
- Inventory restoration after failed transactions

### Database Connection Pooling

- Four reusable PostgreSQL connections
- Four HTTP worker threads
- Asynchronous database queries
- Parameterized SQL queries
- Database operation timeouts
- Database error handling

The connection pool was verified directly using
PostgreSQL's pg_stat_activity system view.

### Warehouse Allocation Engine

ScaleCart implements greedy nearest-warehouse
allocation to minimize a linear distance-weighted
fulfillment cost model.

Features:

- Multi-warehouse order fulfillment
- Distance-based warehouse prioritization
- Deterministic warehouse ordering
- All-or-nothing order allocation
- Read-only allocation previews
- Persistent warehouse allocation records

The in-memory implementation uses a min-heap.
The PostgreSQL-backed preview uses distance-ordered
SQL results followed by greedy allocation in C++.

Time complexity: O(W log W), including sorting,
where W is the number of relevant warehouses.

## Database Design

ScaleCart uses a relational PostgreSQL schema.

| Table | Purpose |
|---|---|
| products | Product information and pricing |
| warehouses | Warehouse information and distances |
| warehouse_stock | Product inventory per warehouse |
| orders | Persistent customer orders |
| order_items | Products associated with orders |
| allocations | Warehouse fulfillment records |

Database design features:

- Primary keys
- Foreign key relationships
- Composite primary keys
- Unique constraints
- CHECK constraints
- Identity-based order IDs
- Generated allocation cost columns
- Timestamp-based order tracking
- Transactional consistency

### Database Indexing

Indexes are implemented for:

- Product-based warehouse stock retrieval
- Order creation timestamps
- Product-based order item retrieval
- Warehouse-based allocation retrieval
- Order status and creation timestamps

PostgreSQL EXPLAIN ANALYZE was used to inspect
query execution plans.

Index performance improvements have not yet been
quantified on large datasets.

## REST API Reference

Base URL:

```text
http://127.0.0.1:8080
```

| Method | Endpoint | Description |
|---|---|---|
| GET | /health | Server health check |
| GET | /products | Retrieve all products |
| GET | /products/{id} | Retrieve a product |
| POST | /products | Create a persistent product |
| POST | /orders | Place a transactional order |
| GET | /orders | Retrieve persistent order history |
| GET | /warehouses | Retrieve warehouse inventory |
| GET | /warehouses/stock/{id} | Retrieve aggregate product stock |
| POST | /warehouses/allocate | Preview optimal warehouse allocation |

All product, order and warehouse endpoints use
PostgreSQL as their persistent storage layer.

### Create Product

POST /products

```json
{
    "id": 201,
    "name": "Monitor",
    "priceInPaise": 1299900,
    "quantity": 100
}
```

### Place Order

POST /orders

```json
{
    "productId": 101,
    "quantity": 10
}
```

Successful orders are persisted together with their
inventory deductions and warehouse allocations.

### Warehouse Allocation Preview

POST /warehouses/allocate

```json
{
    "productId": 101,
    "quantity": 20
}
```

The preview calculates a possible fulfillment plan
without modifying or reserving inventory.

Actual stock availability is revalidated when an
order is placed.

### HTTP Status Codes

| Status | Meaning |
|---|---|
| 200 OK | Successful retrieval or allocation preview |
| 201 Created | Product or order created |
| 400 Bad Request | Invalid request |
| 404 Not Found | Product does not exist |
| 409 Conflict | Duplicate product or insufficient stock |
| 500 Internal Server Error | Unexpected processing error |
| 503 Service Unavailable | Database operation failed |

## Warehouse Allocation Optimization

Consider an order of 10 headphones with the
following initial inventory distribution.

| Warehouse | Distance | Initial Stock | Allocated Units |
|---|---:|---:|---:|
| Warehouse A | 10 km | 5 | 5 |
| Warehouse B | 25 km | 20 | 5 |
| Warehouse C | 60 km | 50 | 0 |

Fulfillment cost model:

```text
Cost Score = Sum(Allocated Quantity x Distance)
```

### Optimization Results

| Metric | Result |
|---|---:|
| Requested quantity | 10 |
| Initial inventory | 75 |
| Remaining inventory | 65 |
| Optimized cost score | 175 unit-km |
| Distant-warehouse baseline | 600 unit-km |
| Simulated cost reduction | 70.83% |

The cost reduction represents a simulated
distance-weighted model, not actual shipping expenses.

## PostgreSQL Concurrent HTTP Benchmark

The PostgreSQL-backed API was evaluated using
a Python stress testing framework based on
ThreadPoolExecutor and standard-library HTTP clients.

### Benchmark Configuration

| Parameter | Value |
|---|---|
| Requests per run | 1,000 |
| Benchmark runs | 6 |
| Total HTTP order requests | 6,000 |
| Concurrent client workers | 20 |
| HTTP worker threads | 4 |
| Database pool connections | 4 |
| Initial inventory per run | 100 |
| Quantity per order | 1 |
| Database | PostgreSQL 16 |
| Environment | Local Windows machine with Docker |

### Benchmark Results

| Run | Time (s) | Throughput (req/s) | Avg Latency (ms) | Checks |
|---|---:|---:|---:|---:|
| 1 | 2.709 | 369.16 | 53.07 | 15/15 |
| 2 | 2.279 | 438.85 | 44.74 | 15/15 |
| 3 | 2.300 | 434.87 | 45.20 | 15/15 |
| 4 | 2.281 | 438.49 | 44.79 | 15/15 |
| 5 | 2.237 | 446.97 | 43.94 | 15/15 |
| 6 | 2.319 | 431.25 | 45.56 | 15/15 |

### Latency Analysis

| Run | Median (ms) | P95 (ms) | P99 (ms) |
|---|---:|---:|---:|
| 1 | 43.31 | 110.69 | 286.88 |
| 2 | 40.50 | 68.22 | 82.72 |
| 3 | 40.81 | 68.49 | 118.38 |
| 4 | 41.98 | 64.91 | 75.61 |
| 5 | 41.37 | 64.39 | 75.67 |
| 6 | 41.64 | 68.09 | 114.25 |

### Aggregate Performance

- Mean per-run throughput: 426.60 requests/sec
- Peak throughput: 446.97 requests/sec
- Mean request latency: 46.22 ms
- Total requests processed: 6,000
- Successfully confirmed orders: 600
- Correctly rejected orders: 5,400
- Unexpected responses: 0
- Observed overselling: 0 units
- Automated validation checks passed: 90/90

### Database-Level Verification

The benchmark results were independently verified
through SQL queries against PostgreSQL.

| Metric | Verified Result |
|---|---:|
| Benchmark products | 6 |
| Persisted orders | 600 |
| Persisted order items | 600 |
| Allocated units | 600 |
| Allocation records | 600 |
| Remaining benchmark inventory | 0 |
| Simulated revenue | INR 60,000 |
| Total fulfillment cost score | 6,000 unit-km |

### Correctness Properties Tested

- Concurrent order processing
- Prevention of inventory overselling
- Inventory conservation
- Unique persistent order IDs
- Persistent order consistency
- Warehouse allocation consistency
- Correct monetary calculations
- Correct HTTP response classification
- Product and warehouse stock consistency

All six benchmark runs passed.

### Benchmark Limitations

These benchmarks represent a local deployment
with 20 concurrent client workers and a single
PostgreSQL database.

Each run contains 100 successful orders and
900 expected insufficient-stock rejections.

The measured throughput therefore represents
a mixed accepted/rejected request workload,
not exclusively successful database transactions.

The test uses a single contested product per run
with stock initially concentrated in one warehouse.

These results do not establish production-scale
capacity or distributed system scalability.

## Historical Performance Benchmarks

The following benchmarks were recorded during
earlier development phases before PostgreSQL
integration.

### Initial In-Memory Concurrency Benchmark

| Run | Time (ms) | Requests/sec |
|---|---:|---:|
| 1 | 11.24 | 88990.14 |
| 2 | 2.87 | 348991.41 |
| 3 | 3.19 | 313087.04 |
| 4 | 3.20 | 312139.09 |
| 5 | 3.34 | 298962.60 |

- Total simulated requests: 5,000
- Concurrent workers: 20
- Observed overselling: 0
- All five runs passed

### Optimized Release Build Benchmark

| Run | Time (ms) | Requests/sec |
|---|---:|---:|
| 1 | 3.37 | 296392.90 |
| 2 | 4.04 | 247579.91 |
| 3 | 2.89 | 346080.64 |
| 4 | 2.28 | 438212.09 |
| 5 | 2.15 | 465029.76 |
| 6 | 2.19 | 455705.43 |

- Peak throughput: 465,030 requests/sec
- Mean throughput: 374,833 requests/sec
- Average execution time: 2.82 ms
- Observed mean throughput increase: 37.59%
- Total simulated requests: 6,000
- Observed overselling: 0
- All six runs passed

These are standalone in-memory simulation
benchmarks excluding HTTP and database overhead.

### Historical In-Memory HTTP Benchmark

| Metric | Result |
|---|---:|
| Total HTTP requests | 1,000 |
| Concurrent workers | 20 |
| Successful orders | 100 |
| Correctly rejected orders | 900 |
| Unexpected responses | 0 |
| Observed overselling | 0 |
| Execution time | 0.975 seconds |
| Throughput | 1,025.88 req/s |
| Average latency | 18.79 ms |
| Median latency | 17.76 ms |
| P95 latency | 29.73 ms |
| P99 latency | 42.21 ms |
| Maximum latency | 55.51 ms |
| Validation checks | 13/13 |

### Backend Performance Comparison

| Metric | In-Memory HTTP | PostgreSQL HTTP |
|---|---:|---:|
| Peak observed throughput | 1,025.88 req/s | 446.97 req/s |
| Persistent storage | No | Yes |
| Database transactions | No | Yes |
| Database row-level locking | No | Yes |
| Observed overselling | 0 | 0 |

The implementations have different storage
and transaction semantics. Their benchmark
results are not directly equivalent measures
of database transaction performance.

## Automated Testing

ScaleCart uses CTest for automated core
regression and concurrency testing.

### Test Coverage

- 16 inventory correctness checks
- 15 warehouse allocation correctness checks
- Boundary and invalid input testing
- Duplicate entity prevention
- Concurrent order processing
- All-or-nothing warehouse allocation

### Repeated Core Stress Testing

| Metric | Result |
|---|---:|
| Test suites | 2 |
| Repetitions per suite | 20 |
| Total suite executions | 40 |
| Individual checks executed | 620 |
| Concurrent purchase requests tested | 40,000 |
| Observed test failures | 0 |
| Observed overselling | 0 |
| Observed partial warehouse orders | 0 |
| Total duration | 1.41 seconds |

Additional database connection, data access
and asynchronous database test executables
are maintained separately from the core
CTest suites.

### PostgreSQL Integration Test Results

| Test Suite | Result |
|---|---|
| Database Connection Test | Passed |
| Database Manager Tests | 14/14 |
| Asynchronous Database Tests | 10/10 |
| Concurrent Async Queries | 20/20 |
| Core Regression Suites | 2/2 |

These read-only integration tests validate product integrity,
warehouse stock consistency, synchronous and asynchronous query
consistency, invalid and missing IDs, and concurrent queries.
They require a nonempty development database without simultaneous
inventory modifications, but do not assume fixed stock or product counts.

## Project Structure

```text
ScaleCart/
|
|-- include/
|   |-- Inventory.h
|   |-- WarehouseManager.h
|   |-- DatabaseManager.h
|
|-- src/
|   |-- main.cpp
|   |-- Inventory.cpp
|   |-- WarehouseManager.cpp
|   |-- Simulation.cpp
|   |-- WarehouseSimulation.cpp
|   |-- DatabaseManager.cpp
|   |-- ApiServer.cpp
|
|-- database/
|   |-- schema.sql
|   |-- seed.sql
|   |-- place_order.sql
|   |-- permissions.sql

|
|-- tests/
|   |-- InventoryTests.cpp
|   |-- WarehouseTests.cpp
|   |-- ApiStressTest.py
|   |-- DatabaseConnectionTest.cpp
|   |-- DatabaseManagerTests.cpp
|   |-- AsyncDatabaseTests.cpp
|
|-- CMakeLists.txt
|-- .gitignore
|-- README.md
```

## Getting Started

### Prerequisites

- C++17-compatible compiler
- CMake
- Ninja
- Drogon with PostgreSQL support
- PostgreSQL 16
- Docker
- Python 3
- Git

### Database Setup

The current development configuration uses:

| Setting | Value |
|---|---|
| Docker container | scalecart-db |
| Database host | 127.0.0.1 |
| Database port | 5433 |
| Database name | scalecart |
| Administrative role | scalecart_admin |
| Application role | scalecart_app |

Create the PostgreSQL database and application
role before initializing the schema.

Execute the database scripts in this order:

1. database/schema.sql
2. database/seed.sql
3. database/place_order.sql
4. database/permissions.sql

Configure the application role with the
required database, schema, table, sequence
and function permissions.

The permissions script assumes the application role already exists.
It does not revoke previously granted broader table privileges.

The application role should not have
superuser privileges or unnecessary
DELETE permissions.

Database credentials must not be committed
to version control.

### Configure Database Permissions

After creating the `scalecart_app` login role and installing
the transactional order function, execute:

```powershell
Get-Content .\database\permissions.sql -Raw | docker exec -i scalecart-db psql -U scalecart_admin -d scalecart -v ON_ERROR_STOP=1
```

The permissions script configures:

- Application database and schema access
- Explicit table-level privileges
- Identity sequence access
- Restricted order function execution
- Separation of administrator and application roles

### Configure Database Password

In PowerShell:

```powershell
$securePassword = Read-Host "Database password" -AsSecureString

$env:SCALECART_DB_PASSWORD = [System.Net.NetworkCredential]::new("", $securePassword).Password

Remove-Variable securePassword
```

The application reads its database password
from the SCALECART_DB_PASSWORD environment
variable.

### Configure and Build

```powershell
cmake -S . -B build -G Ninja
cmake --build build
```

For the current Windows MSYS2 UCRT64 setup,
Drogon and Trantor package paths may need
to be specified explicitly:

```powershell
cmake -S . -B build -G Ninja "-DDrogon_DIR=C:/msys64/ucrt64/lib/cmake/Drogon-shared" "-DTrantor_DIR=C:/msys64/ucrt64/lib/cmake/Trantor-shared"
```

### Build in Release Mode

```powershell
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
```

### Run Core Tests

```powershell
ctest --test-dir build --output-on-failure
```

### Run Repeated Core Stress Tests

```powershell
ctest --test-dir build --repeat until-fail:20 --output-on-failure
```

### Run PostgreSQL Integration Tests

Ensure PostgreSQL is running and the password environment variable
is configured in the same terminal. Avoid concurrent inventory writes.

```powershell
.\build\database_connection_test.exe
.\build\database_manager_tests.exe
.\build\async_database_tests.exe
```

### Start the REST API Server

Ensure PostgreSQL is running and the database
password environment variable is configured.

```powershell
.\build\scalecart_api.exe
```

The server listens on:

```text
http://127.0.0.1:8080
```

### Verify Server Health

```powershell
Invoke-RestMethod http://127.0.0.1:8080/health
```

### Run PostgreSQL HTTP Stress Tests

With the API server running, open another
terminal and execute:

```powershell
python .\tests\ApiStressTest.py
```

The stress test automatically creates a fresh
test product with 100 available units.

It submits 1,000 order requests using 20
concurrent client workers and validates
persistent inventory and order consistency.

Test products and orders remain in PostgreSQL
for inspection after execution.

Run these tests against a development database,
not a production database.

## Security and Reliability

Implemented measures:

- Parameterized SQL queries
- Environment-based database credentials
- Restricted application database permissions
- Input validation
- Database constraints
- Integer-based monetary calculations
- Transactional inventory updates
- Deterministic inventory row locking
- Database operation timeouts
- Controlled database error responses

Authentication, authorization, TLS and rate
limiting are planned for future development.

## Current Limitations

- Single API server instance
- Single PostgreSQL database instance
- No distributed message queue yet
- No Redis caching yet
- No request idempotency mechanism yet
- No automatic retry or dead-letter queue
- Single-product order requests
- Order history pagination not implemented
- Fixed warehouse distances
- Simplified fulfillment cost model
- No production deployment yet
- No distributed failover testing yet

## Development Roadmap

### Completed

- [x] Object-oriented inventory management
- [x] Hash-based product indexing
- [x] Thread-safe inventory processing
- [x] Concurrent flash sale simulation
- [x] Automated regression testing
- [x] Release build performance benchmarking
- [x] Greedy warehouse allocation
- [x] Multithreaded REST API
- [x] Concurrent HTTP stress testing
- [x] PostgreSQL relational schema
- [x] Database indexing
- [x] Persistent product management
- [x] ACID order transactions
- [x] Persistent warehouse allocation
- [x] Asynchronous database operations
- [x] Database connection pooling
- [x] PostgreSQL concurrency stress testing
- [x] Database performance benchmarking

- [x] PostgreSQL integration tests
- [x] Database permissions script

### Planned

- [ ] Request idempotency
- [ ] Redis caching
- [ ] Message queue integration
- [ ] Asynchronous order processing workers
- [ ] Retry mechanisms
- [ ] Dead-letter queue
- [ ] Distributed fault tolerance
- [ ] Multi-instance API deployment
- [ ] Dockerized API services
- [ ] Docker Compose orchestration
- [ ] Cloud deployment
- [ ] Monitoring and observability
- [ ] Continuous integration

## Project Status

Phase 8: PostgreSQL persistence, transactional
order processing and database benchmarking
implemented.

ScaleCart is under active development.

The next development phase focuses on distributed
backend architecture and fault-tolerant
order processing.

## Author

Garima Agarwal

GitHub: https://github.com/garima2210ag
