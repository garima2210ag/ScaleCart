
import json
import time
import math
import statistics
import urllib.request
import urllib.error

from concurrent.futures import ThreadPoolExecutor

# Configuration
BASE_URL = "http://127.0.0.1:8080"

INITIAL_STOCK = 100
TOTAL_REQUESTS = 1000
MAX_WORKERS = 20
PRICE_IN_PAISE = 10000


def api_request(endpoint, method="GET", data=None):

    body = None

    if data is not None:
        body = json.dumps(data).encode("utf-8")

    request = urllib.request.Request(
        BASE_URL + endpoint,
        data=body,
        headers={"Content-Type": "application/json"},
        method=method
    )

    try:
        with urllib.request.urlopen(
            request, timeout=30
        ) as response:

            return (
                response.status,
                json.loads(response.read().decode())
            )

    except urllib.error.HTTPError as error:

        try:
            payload = json.loads(error.read().decode())
        except Exception:
            payload = {}

        return error.code, payload

    except Exception as error:

        return 0, {"message": str(error)}


def require(condition, message):

    if not condition:
        raise RuntimeError(message)


def create_test_product():

    status, response = api_request("/products")

    require(
        status == 200 and response.get("success"),
        "Unable to retrieve products"
    )

    existing_ids = {
        product["id"]
        for product in response["products"]
    }

    # Use a fresh product for every test run
    product_id = 501

    while product_id in existing_ids:
        product_id += 1

    status, response = api_request(
        "/products",
        "POST",
        {
            "id": product_id,
            "name": f"Stress Test Product {product_id}",
            "priceInPaise": PRICE_IN_PAISE,
            "quantity": INITIAL_STOCK
        }
    )

    require(
        status == 201 and response.get("success"),
        f"Product creation failed: {response}"
    )

    status, response = api_request(
        f"/warehouses/stock/{product_id}"
    )

    require(
        status == 200
        and response.get("totalStock") == INITIAL_STOCK,
        "Incorrect initial inventory"
    )

    return product_id


def place_order(product_id):

    start = time.perf_counter()

    status, response = api_request(
        "/orders",
        "POST",
        {
            "productId": product_id,
            "quantity": 1
        }
    )

    latency = (
        time.perf_counter() - start
    ) * 1000

    return status, response, latency


def percentile(values, percent):

    ordered = sorted(values)

    index = max(
        0,
        math.ceil(len(ordered) * percent / 100) - 1
    )

    return ordered[index]


def main():

    print("=" * 60)
    print(" SCALECART POSTGRESQL CONCURRENT STRESS TEST")
    print("=" * 60)

    status, response = api_request("/health")

    require(
        status == 200
        and response.get("status") == "healthy",
        "ScaleCart API is unavailable"
    )

    product_id = create_test_product()

    print(f"Test product ID     : {product_id}")
    print(f"Initial stock       : {INITIAL_STOCK}")
    print(f"Total requests      : {TOTAL_REQUESTS}")
    print(f"Concurrent workers  : {MAX_WORKERS}")

    print("\nStarting concurrent order requests...\n")

    start = time.perf_counter()

    with ThreadPoolExecutor(
        max_workers=MAX_WORKERS
    ) as executor:

        results = list(
            executor.map(
                place_order,
                [product_id] * TOTAL_REQUESTS
            )
        )

    elapsed = time.perf_counter() - start

    successful = [
        response
        for status, response, latency in results
        if status == 201
        and response.get("success") is True
    ]

    rejected = [
        response
        for status, response, latency in results
        if status == 409
        and response.get("error") == "INSUFFICIENT_STOCK"
    ]

    unexpected = [
        (status, response)
        for status, response, latency in results
        if not (
            (
                status == 201
                and response.get("success") is True
            )
            or
            (
                status == 409
                and response.get("error")
                == "INSUFFICIENT_STOCK"
            )
        )
    ]

    latencies = [
        latency
        for status, response, latency in results
    ]

    # Verify persistent inventory
    status, stock_response = api_request(
        f"/warehouses/stock/{product_id}"
    )

    require(
        status == 200 and stock_response.get("success"),
        "Unable to retrieve final warehouse stock"
    )

    final_stock = stock_response["totalStock"]

    status, product_response = api_request(
        f"/products/{product_id}"
    )

    require(
        status == 200 and product_response.get("success"),
        "Unable to retrieve final product stock"
    )

    product_stock = product_response["product"]["quantity"]

    # Verify persistent order history
    status, history_response = api_request("/orders")

    require(
        status == 200 and history_response.get("success"),
        "Unable to retrieve persistent order history"
    )

    test_orders = [
        order
        for order in history_response["orders"]
        if order["productId"] == product_id
    ]

    order_ids = [
        order["orderId"]
        for order in test_orders
    ]

    persisted_quantity = sum(
        order["quantity"]
        for order in test_orders
    )

    allocated_quantity = sum(
        allocation["quantity"]
        for order in test_orders
        for allocation in order["allocations"]
    )

    persisted_revenue = sum(
        order["totalAmountInPaise"]
        for order in test_orders
    )

    oversold_units = max(
        0,
        persisted_quantity - INITIAL_STOCK
    )

    # Print results
    print("=" * 60)
    print(" ORDER PROCESSING RESULTS")
    print("=" * 60)

    print(f"Successful orders   : {len(successful)}")
    print(f"Rejected orders     : {len(rejected)}")
    print(f"Unexpected responses: {len(unexpected)}")
    print(f"Remaining stock     : {final_stock}")
    print(f"Persisted orders    : {len(test_orders)}")
    print(f"Unique order IDs    : {len(set(order_ids))}")
    print(f"Persisted quantity  : {persisted_quantity}")
    print(f"Allocated quantity  : {allocated_quantity}")
    print(f"Oversold units      : {oversold_units}")
    print(f"Revenue (INR)       : {persisted_revenue / 100:.2f}")

    print("\n" + "=" * 60)
    print(" PERFORMANCE METRICS")
    print("=" * 60)

    print(f"Execution time      : {elapsed:.3f} seconds")
    print(f"Throughput          : {TOTAL_REQUESTS / elapsed:.2f} req/s")
    print(f"Average latency     : {statistics.mean(latencies):.2f} ms")
    print(f"Median latency      : {statistics.median(latencies):.2f} ms")
    print(f"P95 latency         : {percentile(latencies, 95):.2f} ms")
    print(f"P99 latency         : {percentile(latencies, 99):.2f} ms")
    print(f"Minimum latency     : {min(latencies):.2f} ms")
    print(f"Maximum latency     : {max(latencies):.2f} ms")

    # Automated correctness checks
    checks = {

        "Exactly 100 successful orders":
            len(successful) == INITIAL_STOCK,

        "Exactly 900 rejected orders":
            len(rejected) == TOTAL_REQUESTS - INITIAL_STOCK,

        "No unexpected responses":
            len(unexpected) == 0,

        "Final warehouse stock is zero":
            final_stock == 0,

        "Product and warehouse stock match":
            product_stock == final_stock,

        "Exactly 100 persisted orders":
            len(test_orders) == INITIAL_STOCK,

        "All persisted order IDs are unique":
            len(set(order_ids)) == len(order_ids),

        "Persisted quantity is correct":
            persisted_quantity == INITIAL_STOCK,

        "Allocated quantity is correct":
            allocated_quantity == INITIAL_STOCK,

        "No inventory overselling":
            oversold_units == 0,

        "Inventory conservation":
            persisted_quantity + final_stock == INITIAL_STOCK,

        "All orders are confirmed":
            all(
                order["status"] == "CONFIRMED"
                for order in test_orders
            ),

        "Revenue is correct":
            persisted_revenue
            == INITIAL_STOCK * PRICE_IN_PAISE,

        "Every order has correct allocations":
            all(
                sum(
                    allocation["quantity"]
                    for allocation in order["allocations"]
                ) == order["quantity"]
                for order in test_orders
            ),

        "Every order has correct pricing":
            all(
                order["unitPriceInPaise"] == PRICE_IN_PAISE
                and order["totalAmountInPaise"]
                == order["quantity"] * PRICE_IN_PAISE
                for order in test_orders
            )
    }

    print("\n" + "=" * 60)
    print(" AUTOMATED VALIDATION")
    print("=" * 60)

    passed = 0

    for name, result in checks.items():

        if result:
            passed += 1

        print(
            f"[{'PASS' if result else 'FAIL'}] {name}"
        )

    print(f"\nChecks passed: {passed}/{len(checks)}")

    if unexpected:

        print("\nSample unexpected responses:")

        for item in unexpected[:5]:
            print(item)

    if passed == len(checks):

        print("\nSTRESS TEST PASSED")

    else:

        print("\nSTRESS TEST FAILED")
        raise SystemExit(1)

    print(f"\nTest product retained: {product_id}")
    print("=" * 60)


if __name__ == "__main__":
    main()
