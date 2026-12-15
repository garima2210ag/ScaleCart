# ScaleCart — Distributed Inventory & Order Management System

A high-performance C++ backend designed for concurrent inventory management, transactional order processing, warehouse allocation, and asynchronous distributed workloads.

## Tech Stack

| Component | Technology |
|---|---|
| Backend | C++17 |
| REST Framework | Drogon |
| Database | PostgreSQL 16 |
| Caching | Redis 7 |
| Message Broker | RabbitMQ 4 |
| Build System | CMake, Ninja |
| Infrastructure | Docker Compose |
| Testing | CTest, Python |

## Key Features

- Thread-safe inventory management
- Concurrent REST API request processing
- ACID-compliant database transactions
- Row-level locking to prevent inventory overselling
- PostgreSQL connection pooling and asynchronous queries
- Greedy distance-based warehouse allocation
- Redis cache-aside architecture with TTL and invalidation
- Persistent request idempotency
- RabbitMQ asynchronous order processing
- Multiple independent order workers
- Publisher confirmations and manual message acknowledgements
- Bounded retries and dead-letter queues
- Persistent order-status tracking
- Automated database initialization
- Docker Compose infrastructure deployment

## System Architecture

```mermaid
flowchart TD
    A[HTTP Client] --> B[C++ Drogon REST API]
    B --> C[Redis Cache]
    B --> D[PostgreSQL]
    B --> E[RabbitMQ Order Queue]
    E --> F[C++ Worker 1]
    E --> G[C++ Worker 2]
    F --> D
    G --> D
    F --> C
    G --> C
    F --> H[Dead Letter Queue]
    G --> H
```

## Engineering Highlights

### Concurrency and Transactional Integrity

PostgreSQL row-level locking and atomic transactions ensure
that competing orders cannot consume the same inventory.

### Persistent Idempotency

Unique request keys and stored transaction responses prevent
duplicate inventory deductions when requests are retried.

### Asynchronous Order Processing

RabbitMQ decouples HTTP request acceptance from order execution.
Independent C++ workers consume messages and persist order outcomes.

### Warehouse Allocation

A greedy allocation strategy prioritizes nearby warehouses
to minimize the modeled distance-based fulfillment cost.

### Fault Tolerance

The system implements publisher confirmations, manual message
acknowledgements, bounded retries, dead-letter routing, and
database-backed duplicate protection.

## Performance Benchmarks

### PostgreSQL Concurrent HTTP Benchmark

| Metric | Observed Result |
|---|---:|
| Total requests tested | 6,000 |
| Concurrent clients per run | 20 |
| Peak throughput | 446.97 requests/sec |
| Mean throughput | 426.60 requests/sec |
| Mean request latency | 46.22 ms |
| Successful orders | 600 |
| Insufficient-stock rejections | 5,400 |
| Observed overselling | 0 |
| Validation checks passed | 90/90 |

### Persistent Idempotency Benchmark

| Metric | Observed Result |
|---|---:|
| Concurrent duplicate requests | 100 |
| Original executions | 1 |
| Idempotent replays | 99 |
| Unique successful order IDs | 1 |
| Validation checks passed | 34/34 |

Benchmarks were conducted locally and are workload-dependent.

## REST API Endpoints

| Method | Endpoint | Description |
|---|---|---|
| GET | /health | API health |
| GET | /products | List products |
| GET | /products/{id} | Retrieve product |
| POST | /products | Create product |
| POST | /orders | Synchronous order |
| POST | /orders/async | Asynchronous order |
| GET | /orders/status | Persistent order outcome |
| GET | /orders | Order history |
| GET | /warehouses | Warehouse inventory |
| GET | /warehouses/stock/{id} | Total product stock |
| POST | /warehouses/allocate | Allocation preview |
| GET | /cache/stats | Cache metrics |

## Project Structure

```text
ScaleCart/
├── database/
│   ├── schema.sql
│   ├── seed.sql
│   ├── permissions.sql
│   ├── place_order.sql
│   ├── idempotency.sql
│   ├── place_order_idempotent.sql
│   └── init.sh
├── include/
├── src/
│   ├── ApiServer.cpp
│   ├── DatabaseManager.cpp
│   ├── CacheManager.cpp
│   ├── MessageQueue.cpp
│   ├── OrderWorker.cpp
│   └── OrderPublisher.cpp
├── tests/
├── docker-compose.yml
├── .env.example
├── CMakeLists.txt
└── README.md
```

## Getting Started

### Prerequisites

- C++17-compatible compiler
- CMake and Ninja
- Drogon with PostgreSQL and Redis support
- rabbitmq-c
- Docker Desktop with Docker Compose
- Python 3

The following build instructions target Windows with MSYS2 UCRT64.

### 1. Clone the repository

```bash
git clone https://github.com/garima2210ag/ScaleCart.git
cd ScaleCart
```

### 2. Configure infrastructure

```powershell
Copy-Item .env.example .env
```

Replace the placeholder passwords in `.env` with local passwords.

```powershell
docker compose up -d --wait
```

PostgreSQL automatically initializes its schema, seed data,
application role, permissions and transactional functions
when a fresh database volume is created.

### 3. Build the application

Ensure the MSYS2 UCRT64 bin directory is available in PATH.

```powershell
cmake -S . -B build -G Ninja "-DDrogon_DIR=C:/msys64/ucrt64/lib/cmake/Drogon-shared" "-DTrantor_DIR=C:/msys64/ucrt64/lib/cmake/Trantor-shared"

cmake --build build
```

### 4. Configure the application password

Run in each terminal that starts an API or worker process.

```powershell
$securePassword = Read-Host "Application password" -AsSecureString
$env:SCALECART_DB_PASSWORD = [System.Net.NetworkCredential]::new("", $securePassword).Password
Remove-Variable securePassword
```

### 5. Start the API

```powershell
.\build\scalecart_api.exe
```

### 6. Start an order worker in another terminal

```powershell
.\build\scalecart_worker.exe
```

Additional worker instances can be started independently.

### 7. Test the API

```powershell
Invoke-RestMethod http://127.0.0.1:8080/health
```

### 8. Submit an asynchronous order

```powershell
$key = [guid]::NewGuid().ToString("N")

Invoke-RestMethod `
    -Uri "http://127.0.0.1:8080/orders/async" `
    -Method Post `
    -ContentType "application/json" `
    -Headers @{"Idempotency-Key" = $key} `
    -Body '{"productId":101,"quantity":2}'
```

Retrieve the outcome after the worker processes the message.

```powershell
Invoke-RestMethod `
    -Uri "http://127.0.0.1:8080/orders/status" `
    -Headers @{"Idempotency-Key" = $key}
```

## Testing

```powershell
ctest --test-dir build --output-on-failure

python tests/DistributedStressTest.py
```

Additional tests cover inventory concurrency, warehouse allocation,
database connectivity, asynchronous database operations,
persistent idempotency and Redis caching.

Some benchmark scripts require prepared test inventory.

## Design Trade-offs and Limitations

- RabbitMQ uses at-least-once processing semantics with
  database-backed idempotent order execution.
- Redis caching is eventually consistent.
- PostgreSQL is the authoritative inventory data source.
- Order status may be unknown until a worker commits an outcome.
- Warehouse allocation uses a simplified distance-based cost model.
- Infrastructure services are containerized; C++ application
  processes currently run natively.
- The current deployment is a local development environment,
  not a production high-availability cluster.
- Authentication, authorization, TLS, distributed tracing,
  and transactional outbox support are future improvements.

## Future Enhancements

- Full application containerization
- Cloud deployment and horizontal scaling
- Authentication and role-based access control
- Transactional outbox pattern
- Prometheus and Grafana monitoring
- CI/CD automation
- Distributed tracing

## Author

**Garima Agarwal**

GitHub: https://github.com/garima2210ag
