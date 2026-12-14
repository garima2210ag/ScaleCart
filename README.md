# ScaleCart

A scalable inventory and order management system
built using C++.

## Objectives

- Efficient inventory management
- Concurrent order processing
- Prevention of overselling
- Intelligent warehouse allocation
- Distributed backend architecture
- Fault-tolerant order processing

## Technology Stack

- C++17
- STL
- CMake
- Ninja
- Git

## Project Status

Currently under development.
## Implemented Features

- Object-oriented inventory management
- Hash-based product indexing
- Order processing and order history
- Unique session-based order IDs
- Thread-safe inventory operations
- Mutex-based race condition prevention
- Concurrent flash sale simulation
- Atomic request counters
- Performance benchmarking

## Concurrency Benchmark

Simulation configuration:

- Customer requests: 1,000 per run
- Worker threads: 20
- Initial inventory: 100 units
- Number of test runs: 5

| Run | Time (ms) | Requests/sec |
|-----|-----------|--------------|
| 1 | 11.24 | 88990.14 |
| 2 | 2.87 | 348991.41 |
| 3 | 3.19 | 313087.04 |
| 4 | 3.20 | 312139.09 |
| 5 | 3.34 | 298962.60 |

### Correctness Results

- Successful orders per run: 100
- Rejected orders per run: 900
- Remaining stock: 0
- Oversold units: 0
- Total requests tested: 5,000
- All five simulation runs passed.

### Current Limitations

- In-memory storage
- Single-process architecture
- Global mutex contention
- No persistent database yet
- Benchmarks exclude network and database overhead
## Automated Testing

ScaleCart uses CTest for automated regression
and concurrency testing.

### Test Coverage

- 16 inventory correctness checks
- 15 warehouse allocation correctness checks
- Boundary and invalid input testing
- Duplicate entity prevention
- Concurrent order processing
- All-or-nothing warehouse allocation

### Stress Test Results

- Test suites: 2
- Repetitions per suite: 20
- Total suite executions: 40
- Individual checks executed: 620
- Concurrent purchase requests tested: 40,000
- Observed test failures: 0
- Observed overselling: 0
- Observed partial warehouse orders: 0
- Total stress test duration: 1.41 seconds

### Running Tests

    cmake --build build
    ctest --test-dir build --output-on-failure

### Stress Testing

    ctest --test-dir build --repeat until-fail:20 --output-on-failure

## Modular Architecture

The project separates core business logic
into a reusable C++ library, scalecart_core.

The CLI application and automated test suites
share this core library.
## Performance Optimization

ScaleCart supports an optimized Release build
using CMake compiler optimization settings.

### Release Build Benchmark

Configuration:
- 1,000 customer requests per run
- 20 concurrent worker threads
- Initial stock: 100 units
- Total benchmark runs: 6

| Run | Time (ms) | Requests/sec |
|-----|-----------|--------------|
| 1 | 3.37 | 296392.90 |
| 2 | 4.04 | 247579.91 |
| 3 | 2.89 | 346080.64 |
| 4 | 2.28 | 438212.09 |
| 5 | 2.15 | 465029.76 |
| 6 | 2.19 | 455705.43 |

### Observed Performance Results

- Peak throughput: 465,030 requests/sec
- Mean throughput: 374,833 requests/sec
- Average execution time: 2.82 ms
- Observed mean throughput increase: 37.59%
- Total simulated requests: 6,000
- Oversold units: 0
- All six benchmark runs passed.

These results represent local, in-memory
simulation benchmarks, not production HTTP
or database transaction throughput.

### Building in Release Mode

    cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build-release
    ctest --test-dir build-release --output-on-failure
    ## REST API Development

ScaleCart exposes a multithreaded REST API using the Drogon C++ web framework.

### Implemented Endpoints

| Method | Endpoint | Description |
|---|---|---|
| GET | /health | Server health check |
| GET | /products | Retrieve all products |
| GET | /products/{id} | Retrieve a specific product |
| POST | /products | Create a new product |
| POST | /orders | Place a thread-safe order |
| GET | /orders | Retrieve order history |

## Concurrent HTTP Stress Testing

A Python-based stress testing framework was implemented using ThreadPoolExecutor and standard-library HTTP clients to evaluate backend correctness and performance under concurrent requests.

### Benchmark Configuration

- Total HTTP order requests: 1,000
- Concurrent client workers: 20
- HTTP server threads: 4
- Initial inventory: 100 units
- Framework: Drogon C++
- Environment: Local Windows development machine

### Benchmark Results

| Metric | Result |
|---|---:|
| Successful orders | 100 |
| Correctly rejected orders | 900 |
| Unexpected errors | 0 |
| Oversold units | 0 |
| Remaining inventory | 0 |
| Unique new order IDs | 100 |
| Execution time | 0.975 seconds |
| HTTP throughput | 1,025.88 requests/sec |
| Average latency | 18.79 ms |
| Median latency | 17.76 ms |
| P95 latency | 29.73 ms |
| P99 latency | 42.21 ms |
| Maximum latency | 55.51 ms |
| Consistency checks passed | 13/13 |

### Correctness Guarantees Tested

- Thread-safe inventory updates
- Prevention of inventory overselling
- Unique order ID generation within the server process
- Inventory conservation
- Order history consistency
- Correct HTTP response classification
- Consistency between API responses and recorded orders

All 13 consistency checks passed during the benchmark.

### Run the HTTP Stress Test

Start the ScaleCart API server and create a fresh flash sale product with ID 501 and 100 available units.

Execute:

`python tests/ApiStressTest.py`

### Current Limitations

These benchmarks represent a local, single-process, in-memory backend. Database persistence, distributed concurrency control, request idempotency and production deployment are planned for subsequent development phases.
## Warehouse Allocation REST API

ScaleCart exposes its greedy warehouse allocation engine through REST endpoints, enabling distance-based fulfillment across multiple warehouses.

### Warehouse Endpoints

| Method | Endpoint | Description |
|---|---|---|
| GET | /warehouses | Retrieve warehouse inventory |
| GET | /warehouses/stock/{id} | Retrieve aggregate product stock |
| POST | /warehouses/allocate | Allocate inventory across warehouses |

### Implementation Features

- Greedy nearest-warehouse allocation using a min-heap.
- Thread-safe warehouse inventory management using mutexes.
- Multi-warehouse order fulfillment.
- All-or-nothing stock allocation.
- Distance-weighted fulfillment cost calculation.
- JSON request validation and HTTP error handling.
- Worst-case allocation time complexity of O(W log W), where W is the number of warehouses.

### Allocation Example

For a request of 10 headphones:

| Warehouse | Distance | Allocated Quantity |
|---|---:|---:|
| Warehouse A | 10 km | 5 |
| Warehouse B | 25 km | 5 |
| Warehouse C | 60 km | 0 |

- Initial stock: 75 units
- Allocated quantity: 10 units
- Verified final stock: 65 units
- Expected optimized cost score: 175 unit-km
- Distant-warehouse baseline: 600 unit-km
- Simulated cost reduction: 70.83%

### Current Limitations

Warehouse inventory and customer order inventory are currently maintained independently. Both are stored in memory and reset upon server restart. Database-backed integration is planned for the next development phase.