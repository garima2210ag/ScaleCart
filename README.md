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

