import json
import time
import uuid
import sys

from concurrent.futures import ThreadPoolExecutor
from urllib.request import Request, urlopen
from urllib.error import HTTPError, URLError


BASE_URL = "http://127.0.0.1:8080"

INITIAL_STOCK = 100
TOTAL_REQUESTS = 100
MAX_WORKERS = 20

RUN_ID = uuid.uuid4().hex

passed = 0
failed = 0


def api_request(method, path, payload=None, key=None):

    headers = {
        "Content-Type": "application/json"
    }

    if key is not None:
        headers["Idempotency-Key"] = key

    data = None

    if payload is not None:
        data = json.dumps(payload).encode("utf-8")

    request = Request(
        BASE_URL + path,
        data=data,
        headers=headers,
        method=method
    )

    try:
        with urlopen(request, timeout=30) as response:
            return (
                response.status,
                json.loads(response.read().decode("utf-8"))
            )

    except HTTPError as error:
        try:
            body = json.loads(error.read().decode("utf-8"))
        except ValueError:
            body = {"error": "INVALID_HTTP_RESPONSE"}

        return error.code, body

    except (URLError, TimeoutError, OSError, ValueError) as error:
        return 0, {"error": str(error)}


def check(description, condition):

    global passed, failed

    if condition:
        passed += 1
        print("[PASS]", description)

    else:
        failed += 1
        print("[FAIL]", description)


def require(description, condition):

    check(description, condition)

    if not condition:
        print("Cannot continue safely.")
        sys.exit(1)


def place_order(product_id, quantity, key=None):

    return api_request(
        "POST",
        "/orders",
        {
            "productId": product_id,
            "quantity": quantity
        },
        key
    )


def get_stock(product_id):

    status, response = api_request(
        "GET",
        f"/warehouses/stock/{product_id}"
    )

    if status != 200:
        raise RuntimeError("Stock query failed")

    return response["totalStock"]


def get_order_id(response):

    return response.get("order", {}).get("orderId")


def create_test_product():

    status, response = api_request("GET", "/products")

    require(
        "Product API available",
        status == 200 and response.get("success") is True
    )

    existing_ids = {
        product["id"]
        for product in response["products"]
    }

    product_id = 701

    while product_id in existing_ids:
        product_id += 1

    status, response = api_request(
        "POST",
        "/products",
        {
            "id": product_id,
            "name": f"Idempotency Test Product {product_id}",
            "priceInPaise": 10000,
            "quantity": INITIAL_STOCK
        }
    )

    require(
        "Isolated test product created",
        status == 201 and response.get("success") is True
    )

    require(
        "Initial inventory is 100",
        get_stock(product_id) == INITIAL_STOCK
    )

    return product_id


def main():

    print("=" * 60)
    print("SCALECART IDEMPOTENCY TEST SUITE")
    print("=" * 60)

    product_id = create_test_product()

    sequential_key = f"{RUN_ID}-sequential"
    concurrent_key = f"{RUN_ID}-concurrent"
    failure_key = f"{RUN_ID}-failure"

    print("\nTest product:", product_id)

    # ----------------------------------------
    # Test 1: Sequential duplicate requests
    # ----------------------------------------

    print("\n1. Sequential duplicate testing")

    status1, response1 = place_order(
        product_id, 10, sequential_key
    )

    status2, response2 = place_order(
        product_id, 10, sequential_key
    )

    check(
        "Original order successful",
        status1 == 201 and response1.get("success") is True
    )

    check(
        "Original response is not a replay",
        response1.get("idempotentReplay") is False
    )

    check(
        "Duplicate request successful",
        status2 == 201 and response2.get("success") is True
    )

    check(
        "Duplicate marked as replay",
        response2.get("idempotentReplay") is True
    )

    check(
        "Both responses contain identical order ID",
        get_order_id(response1) is not None
        and get_order_id(response1) == get_order_id(response2)
    )

    check(
        "Inventory deducted only once",
        get_stock(product_id) == 90
    )

    # ----------------------------------------
    # Test 2: Conflicting payload
    # ----------------------------------------

    print("\n2. Conflicting payload testing")

    status, response = place_order(
        product_id, 20, sequential_key
    )

    check(
        "Conflicting payload returns HTTP 409",
        status == 409
    )

    check(
        "Correct conflict error code",
        response.get("error") == "IDEMPOTENCY_CONFLICT"
    )

    check(
        "Conflict does not modify inventory",
        get_stock(product_id) == 90
    )

    # ----------------------------------------
    # Test 3: Concurrent duplicate requests
    # ----------------------------------------

    print("\n3. Concurrent duplicate testing")

    def worker(_):
        return place_order(
            product_id, 5, concurrent_key
        )

    start = time.perf_counter()

    with ThreadPoolExecutor(max_workers=MAX_WORKERS) as executor:
        results = list(
            executor.map(worker, range(TOTAL_REQUESTS))
        )

    elapsed = time.perf_counter() - start

    successful = [
        response
        for status, response in results
        if status == 201 and response.get("success") is True
    ]

    originals = [
        response for response in successful
        if response.get("idempotentReplay") is False
    ]

    replays = [
        response for response in successful
        if response.get("idempotentReplay") is True
    ]

    order_ids = {
        get_order_id(response)
        for response in successful
    }

    check(
        "All 100 requests successful",
        len(successful) == TOTAL_REQUESTS
    )

    check(
        "Exactly one original order",
        len(originals) == 1
    )

    check(
        "Exactly 99 replayed responses",
        len(replays) == TOTAL_REQUESTS - 1
    )

    check(
        "All requests return the same order ID",
        len(order_ids) == 1 and None not in order_ids
    )

    check(
        "Concurrent requests deduct stock only once",
        get_stock(product_id) == 85
    )

    print("\nConcurrent benchmark")
    print("Requests:", TOTAL_REQUESTS)
    print("Workers:", MAX_WORKERS)
    print("Original orders:", len(originals))
    print("Replayed responses:", len(replays))
    print("Unique order IDs:", len(order_ids))
    print(f"Elapsed time: {elapsed:.3f} seconds")
    print(f"Throughput: {TOTAL_REQUESTS / elapsed:.2f} req/sec")

    # ----------------------------------------
    # Test 4: Failed request replay
    # ----------------------------------------

    print("\n4. Failure replay testing")

    status1, failure1 = place_order(
        product_id, 1000, failure_key
    )

    status2, failure2 = place_order(
        product_id, 1000, failure_key
    )

    check(
        "Insufficient stock correctly rejected",
        status1 == 409
        and failure1.get("error") == "INSUFFICIENT_STOCK"
    )

    check(
        "Original failure is not a replay",
        failure1.get("idempotentReplay") is False
    )

    check(
        "Repeated failure returns cached error",
        status2 == 409
        and failure2.get("error") == "INSUFFICIENT_STOCK"
        and failure2.get("idempotentReplay") is True
    )

    check(
        "Failed orders do not modify inventory",
        get_stock(product_id) == 85
    )

    # ----------------------------------------
    # Test 5: Invalid idempotency keys
    # ----------------------------------------

    print("\n5. Invalid key testing")

    status, response = place_order(
        product_id, 1, "x" * 129
    )

    check(
        "Oversized key rejected",
        status == 400
        and response.get("error") == "INVALID_IDEMPOTENCY_KEY"
    )

    status, response = place_order(
        product_id, 1, ""
    )

    check(
        "Empty key rejected",
        status == 400
        and response.get("error") == "INVALID_IDEMPOTENCY_KEY"
    )

    status, response = place_order(
        product_id, 1, "invalid key"
    )

    check(
        "Key containing whitespace rejected",
        status == 400
        and response.get("error") == "INVALID_IDEMPOTENCY_KEY"
    )

    check(
        "Invalid keys do not modify inventory",
        get_stock(product_id) == 85
    )

    # ----------------------------------------
    # Test 6: Backward compatibility
    # ----------------------------------------

    print("\n6. Backward compatibility testing")

    status, response = place_order(
        product_id, 1
    )

    check(
        "Order without idempotency key still works",
        status == 201 and response.get("success") is True
    )

    check(
        "Final inventory equals 84",
        get_stock(product_id) == 84
    )

    # ----------------------------------------
    # Test 7: Persistent order verification
    # ----------------------------------------

    print("\n7. Persistent order verification")

    status, response = api_request("GET", "/orders")

    require(
        "Persistent order history available",
        status == 200 and response.get("success") is True
    )

    orders = [
        order
        for order in response.get("orders", [])
        if order.get("productId") == product_id
    ]

    check(
        "Exactly three persistent orders",
        len(orders) == 3
    )

    check(
        "Persistent order IDs are unique",
        len({order["orderId"] for order in orders}) == 3
    )

    total_ordered = sum(
        order["quantity"]
        for order in orders
    )

    total_allocated = sum(
        allocation["quantity"]
        for order in orders
        for allocation in order.get("allocations", [])
    )

    check(
        "Exactly 16 units ordered",
        total_ordered == 16
    )

    check(
        "Exactly 16 units allocated",
        total_allocated == 16
    )

    check(
        "Inventory conservation verified",
        get_stock(product_id) + total_ordered == INITIAL_STOCK
    )

    check(
        "All persistent orders confirmed",
        all(order["status"] == "CONFIRMED" for order in orders)
    )

    print("\n" + "=" * 60)
    print("FINAL RESULTS")
    print("=" * 60)

    print("Passed:", passed)
    print("Failed:", failed)
    print("Total:", passed + failed)

    print("\nTest product ID:", product_id)
    print("Sequential key:", sequential_key)
    print("Concurrent key:", concurrent_key)
    print("Failure key:", failure_key)
    print("Final stock:", get_stock(product_id))

    if failed == 0:
        print("\nALL CHECKS PASSED")
    else:
        print("\nSOME CHECKS FAILED")
        sys.exit(1)


if __name__ == "__main__":
    main()
    