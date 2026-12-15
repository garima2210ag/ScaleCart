import urllib.request
import subprocess
import time
import statistics
import json
import math

BASE_URL = "http://127.0.0.1:8080"
PRODUCT_ID = 702
REQUESTS = 100

KEY = f"scalecart:cache:product:{PRODUCT_ID}"


def clear_cache():
    subprocess.run(
        [
            "docker", "exec", "scalecart-redis",
            "redis-cli", "DEL", KEY
        ],
        stdout=subprocess.DEVNULL,
        check=True
    )


def request_product():
    start = time.perf_counter()

    with urllib.request.urlopen(
        f"{BASE_URL}/products/{PRODUCT_ID}",
        timeout=15
    ) as response:

        data = json.loads(response.read())
        cache_status = response.headers.get("X-Cache")

    elapsed = (time.perf_counter() - start) * 1000

    assert data["success"]
    assert data["product"]["id"] == PRODUCT_ID
    assert data["product"]["quantity"] == 80

    return elapsed, cache_status


def percentile(values, p):
    ordered = sorted(values)
    index = math.ceil(len(ordered) * p / 100) - 1
    return ordered[max(0, index)]


def print_metrics(name, values):
    print(f"\n{name}")
    print(f"Requests: {len(values)}")
    print(f"Average: {statistics.mean(values):.3f} ms")
    print(f"Median: {statistics.median(values):.3f} ms")
    print(f"P95: {percentile(values, 95):.3f} ms")
    print(f"P99: {percentile(values, 99):.3f} ms")
    print(f"Minimum: {min(values):.3f} ms")
    print(f"Maximum: {max(values):.3f} ms")


print("=" * 60)
print("SCALECART REDIS CACHE BENCHMARK")
print("=" * 60)

cold = []
warm = []

print("\nTesting 100 cold-cache requests...")

for i in range(REQUESTS):
    clear_cache()

    latency, status = request_product()

    assert status == "MISS", f"Expected MISS, got {status}"

    cold.append(latency)

    # Allow asynchronous cache population
    time.sleep(0.05)

print("Cold-cache tests passed.")

print("\nTesting 100 warm-cache requests...")

clear_cache()
request_product()
time.sleep(0.5)

for i in range(REQUESTS):
    latency, status = request_product()

    assert status == "HIT", f"Expected HIT, got {status}"

    warm.append(latency)

print("Warm-cache tests passed.")

print_metrics("COLD CACHE (PostgreSQL fallback)", cold)
print_metrics("WARM CACHE (Redis HIT)", warm)

cold_avg = statistics.mean(cold)
warm_avg = statistics.mean(warm)

speedup = cold_avg / warm_avg
reduction = (1 - warm_avg / cold_avg) * 100

print("\n" + "=" * 60)
print("PERFORMANCE COMPARISON")
print("=" * 60)

print(f"Total measured requests: {REQUESTS * 2}")
print(f"Cold average: {cold_avg:.3f} ms")
print(f"Warm average: {warm_avg:.3f} ms")
print(f"Speedup: {speedup:.2f}x")
print(f"Latency reduction: {reduction:.2f}%")

print("\nALL BENCHMARK CHECKS PASSED")
