import json
import time
import uuid
import urllib.request
import urllib.error
from concurrent.futures import ThreadPoolExecutor

BASE_URL = "http://127.0.0.1:8080"
PRODUCT_ID = 100000000 + uuid.uuid4().int % 900000000
INITIAL_STOCK = 100
UNIQUE_ORDERS = 200
DUPLICATES = 3
WORKERS = 10
RUN_ID = uuid.uuid4().hex


def request(path, method="GET", data=None, key=None):
    headers = {"Content-Type": "application/json"}

    if key:
        headers["Idempotency-Key"] = key

    body = json.dumps(data).encode() if data is not None else None

    req = urllib.request.Request(
        BASE_URL + path,
        data=body,
        headers=headers,
        method=method
    )

    try:
        with urllib.request.urlopen(req, timeout=20) as response:
            return response.status, json.loads(response.read())

    except urllib.error.HTTPError as error:
        return error.code, json.loads(error.read())


# Create isolated test product
status, result = request(
    "/products",
    "POST",
    {
        "id": PRODUCT_ID,
        "name": "Distributed Stress Test " + RUN_ID,
        "priceInPaise": 10000,
        "quantity": INITIAL_STOCK
    }
)

assert status == 201, result

keys = [
    f"distributed-{RUN_ID}-{i}"
    for i in range(UNIQUE_ORDERS)
]

messages = [
    key
    for key in keys
    for _ in range(DUPLICATES)
]


def submit(key):
    for attempt in range(5):
        try:
            status, result = request(
                "/orders/async",
                "POST",
                {
                    "productId": PRODUCT_ID,
                    "quantity": 1
                },
                key
            )

            if status == 202:
                return True

            if status != 503:
                return False

        except (OSError, TimeoutError):
            pass

        time.sleep(0.5 * (attempt + 1))

    return False


print("\nSCALECART DISTRIBUTED STRESS TEST")
print("=" * 45)
print("Product ID:", PRODUCT_ID)
print("Initial stock:", INITIAL_STOCK)
print("Unique orders:", UNIQUE_ORDERS)
print("Total submissions:", len(messages))

start = time.perf_counter()

with ThreadPoolExecutor(max_workers=WORKERS) as pool:
    submissions = list(pool.map(submit, messages))

publish_time = time.perf_counter() - start

accepted = sum(submissions)

print("\nAccepted submissions:", accepted)
print("Failed submissions:", len(messages) - accepted)
print(f"Publishing time: {publish_time:.2f}s")
print(f"Publishing throughput: {accepted / publish_time:.2f} req/s")

# Wait for committed database outcomes
pending = set(keys)
completed = {}
deadline = time.monotonic() + 180

print("\nWaiting for workers...")

while pending and time.monotonic() < deadline:

    for key in list(pending):
        try:
            status, result = request(
                "/orders/status",
                key=key
            )

            if status == 200 and result["status"] in (
                "COMPLETED", "REJECTED"
            ):
                completed[key] = result
                pending.remove(key)

        except (OSError, TimeoutError):
            pass

    if pending:
        time.sleep(1)

elapsed = time.perf_counter() - start

successful = [
    result for result in completed.values()
    if result["status"] == "COMPLETED"
]

rejected = [
    result for result in completed.values()
    if result["status"] == "REJECTED"
]

order_ids = {
    result["result"]["order"]["orderId"]
    for result in successful
}

status, stock = request(
    f"/warehouses/stock/{PRODUCT_ID}"
)

assert status == 200, stock

remaining = stock["totalStock"]

checks = {
    "All submissions accepted": accepted == 600,
    "All unique orders resolved": len(completed) == 200,
    "Exactly 100 successful orders": len(successful) == 100,
    "Exactly 100 rejected orders": len(rejected) == 100,
    "No duplicate successful order IDs": len(order_ids) == 100,
    "All rejections due to insufficient stock": all(
        r["result"].get("error") == "INSUFFICIENT_STOCK"
        for r in rejected
    ),
    "No negative inventory": remaining >= 0,
    "Final stock is zero": remaining == 0,
    "Stock conservation": INITIAL_STOCK - len(successful) == remaining,
    "No unresolved orders": len(pending) == 0
}

print("\nFINAL RESULTS")
print("=" * 45)
print("Successful orders:", len(successful))
print("Rejected orders:", len(rejected))
print("Unique successful order IDs:", len(order_ids))
print("Unresolved orders:", len(pending))
print("Final stock:", remaining)
print(f"Total elapsed time: {elapsed:.2f}s")
print(f"Unique outcomes/sec: {len(completed) / elapsed:.2f}")

print("\nVALIDATION CHECKS")

for name, passed in checks.items():
    print(f"[{'PASS' if passed else 'FAIL'}] {name}")

print(f"\nPassed: {sum(checks.values())}/{len(checks)}")

if not all(checks.values()):
    raise SystemExit(1)