
import json
import time
import math
import statistics
import urllib.request
import urllib.error

from concurrent.futures import ThreadPoolExecutor


# Stress test configuration
BASE_URL = "http://127.0.0.1:8080"
PRODUCT_ID = 501
INITIAL_STOCK = 100
TOTAL_REQUESTS = 1000
WORKER_COUNT = 20
TIMEOUT = 10


# Send an HTTP request
def send_request(path, method="GET", payload=None):

    data = None

    if payload is not None:
        data = json.dumps(payload).encode("utf-8")

    request = urllib.request.Request(
        BASE_URL + path,
        data=data,
        headers={"Content-Type": "application/json"},
        method=method
    )

    try:
        with urllib.request.urlopen(
            request, timeout=TIMEOUT
        ) as response:

            return (
                response.status,
                json.loads(response.read().decode("utf-8"))
            )

    except urllib.error.HTTPError as error:

        return (
            error.code,
            json.loads(error.read().decode("utf-8"))
        )


# Simulate one customer
def place_order(customer_id):

    start = time.perf_counter()

    try:

        status, response = send_request(
            "/orders",
            method="POST",
            payload={
                "productId": PRODUCT_ID,
                "quantity": 1
            }
        )

        latency = (time.perf_counter() - start) * 1000

        return {
            "customerId": customer_id,
            "status": status,
            "response": response,
            "latency": latency
        }

    except Exception as error:

        latency = (time.perf_counter() - start) * 1000

        return {
            "customerId": customer_id,
            "status": 0,
            "response": {"message": str(error)},
            "latency": latency
        }


# Calculate nearest-rank percentile
def percentile(values, p):

    sorted_values = sorted(values)

    index = math.ceil(
        (p / 100) * len(sorted_values)
    ) - 1

    return sorted_values[max(0, index)]


# Retrieve product stock
def get_stock():

    status, response = send_request(
        f"/products/{PRODUCT_ID}"
    )

    if status != 200:
        raise RuntimeError("Flash sale product not found")

    return response["product"]["quantity"]


# Retrieve all recorded orders
def get_orders():

    status, response = send_request("/orders")

    if status != 200:
        raise RuntimeError("Unable to retrieve order history")

    return response["orders"]


# Main stress test
def main():

    print("=" * 50)
    print("       SCALECART HTTP STRESS TEST")
    print("=" * 50)

    # Verify server availability
    status, health = send_request("/health")

    if status != 200:
        print("ERROR: API server is unavailable")
        return 1

    print("API Server: ONLINE")

    initial_stock = get_stock()

    initial_orders = get_orders()

    initial_order_ids = {
        order["orderId"]
        for order in initial_orders
    }

    print(f"Product ID: {PRODUCT_ID}")
    print(f"Initial Stock: {initial_stock}")
    print(f"Total Requests: {TOTAL_REQUESTS}")
    print(f"Concurrent Workers: {WORKER_COUNT}")

    # Prevent invalid benchmark runs
    if initial_stock != INITIAL_STOCK:

        print("\nERROR: Expected exactly 100 units.")
        print("Use a fresh flash sale product.")
        return 1

    print("\nSending concurrent HTTP requests...")

    start = time.perf_counter()

    # Execute concurrent customer requests
    with ThreadPoolExecutor(
        max_workers=WORKER_COUNT
    ) as executor:

        results = list(
            executor.map(
                place_order,
                range(1, TOTAL_REQUESTS + 1)
            )
        )

    duration = time.perf_counter() - start

    # Classify responses
    successful = []
    rejected = []
    unexpected = []

    for result in results:

        status = result["status"]
        response = result["response"]

        if (
            status == 201
            and response.get("success") is True
            and isinstance(response.get("order"), dict)
        ):

            successful.append(result)

        elif (
            status == 409
            and response.get("success") is False
            and response.get("message") == "Insufficient stock"
        ):

            rejected.append(result)

        else:

            unexpected.append(result)

    # Retrieve final server state
    final_stock = get_stock()
    final_orders = get_orders()

    new_orders = [
        order for order in final_orders
        if order["orderId"] not in initial_order_ids
        and order["productId"] == PRODUCT_ID
    ]

    order_ids = [
        result["response"]["order"]["orderId"]
        for result in successful
    ]

    recorded_ids = {
        order["orderId"]
        for order in new_orders
    }

    unique_order_ids = len(set(order_ids))

    total_units_sold = sum(
        order["quantity"]
        for order in new_orders
    )

    oversold_units = max(
        0, total_units_sold - initial_stock
    )

    # Calculate performance metrics
    latencies = [
        result["latency"]
        for result in results
    ]

    throughput = TOTAL_REQUESTS / duration

    print("\n" + "=" * 50)
    print("              TEST RESULTS")
    print("=" * 50)

    print(f"Total Requests:       {len(results)}")
    print(f"Successful Orders:    {len(successful)}")
    print(f"Rejected Orders:      {len(rejected)}")
    print(f"Unexpected Errors:    {len(unexpected)}")
    print(f"Remaining Stock:      {final_stock}")
    print(f"Recorded New Orders:  {len(new_orders)}")
    print(f"Unique Order IDs:     {unique_order_ids}")
    print(f"Total Units Sold:     {total_units_sold}")
    print(f"Oversold Units:       {oversold_units}")

    print("\n" + "-" * 50)
    print("           PERFORMANCE METRICS")
    print("-" * 50)

    print(f"Execution Time:       {duration:.3f} sec")
    print(f"Throughput:           {throughput:.2f} requests/sec")

    print(
        f"Average Latency:      "
        f"{statistics.mean(latencies):.2f} ms"
    )

    print(
        f"Median Latency:       "
        f"{statistics.median(latencies):.2f} ms"
    )

    print(
        f"P95 Latency:          "
        f"{percentile(latencies, 95):.2f} ms"
    )

    print(
        f"P99 Latency:          "
        f"{percentile(latencies, 99):.2f} ms"
    )

    print(f"Minimum Latency:      {min(latencies):.2f} ms")
    print(f"Maximum Latency:      {max(latencies):.2f} ms")

    # Verify correctness and consistency
    checks = {

        "All requests processed":
            len(results) == TOTAL_REQUESTS,

        "Exactly 100 successful orders":
            len(successful) == INITIAL_STOCK,

        "Exactly 900 rejected orders":
            len(rejected) == TOTAL_REQUESTS - INITIAL_STOCK,

        "No unexpected errors":
            len(unexpected) == 0,

        "Zero remaining stock":
            final_stock == 0,

        "Zero overselling":
            oversold_units == 0,

        "Correct recorded order count":
            len(new_orders) == len(successful),

        "Unique order IDs":
            unique_order_ids == len(successful),

        "Response IDs match recorded orders":
            set(order_ids) == recorded_ids,

        "Inventory conservation":
            initial_stock == final_stock + total_units_sold,

        "Correct order quantities":
            all(order["quantity"] == 1 for order in new_orders),

        "All new orders confirmed":
            all(
                order["status"] == "CONFIRMED"
                for order in new_orders
            ),

        "Globally unique order IDs":
            len({
                order["orderId"]
                for order in final_orders
            }) == len(final_orders)
    }

    print("\n" + "=" * 50)
    print("          CONSISTENCY VERIFICATION")
    print("=" * 50)

    for name, passed in checks.items():

        result = "PASS" if passed else "FAIL"

        print(f"[{result}] {name}")

    if unexpected:

        print("\nUnexpected error samples:")

        for error in unexpected[:5]:
            print(error)

    print("\n" + "=" * 50)

    if all(checks.values()):

        print("ALL CHECKS PASSED!")
        print("ZERO OVERSELLING UNDER CONCURRENT HTTP LOAD")

        print("=" * 50)
        return 0

    else:

        print("STRESS TEST FAILED!")

        print("=" * 50)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())

