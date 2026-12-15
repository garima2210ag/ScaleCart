const API = "/api";

const $ = id => document.getElementById(id);

const money = value =>
    new Intl.NumberFormat("en-IN", {
        style: "currency",
        currency: "INR"
    }).format(value);

function escapeHTML(value) {
    return String(value).replace(/[&<>"']/g, char => ({
        "&": "&amp;",
        "<": "&lt;",
        ">": "&gt;",
        '"': "&quot;",
        "'": "&#39;"
    })[char]);
}

async function request(path, options = {}) {
    const response = await fetch(API + path, {
        ...options,
        cache: "no-store",
        signal: AbortSignal.timeout(10000)
    });

    const data = await response.json();

    if (!response.ok || data.success === false) {
        throw new Error(
            data.message || data.error ||
            `Request failed: ${response.status}`
        );
    }

    return {
        data,
        cache: response.headers.get("X-Cache")
    };
}

async function checkHealth() {
    try {
        await request("/health");

        $("healthBadge").textContent = "● API Online";
        $("healthBadge").className = "status online";

    } catch {
        $("healthBadge").textContent = "● API Offline";
        $("healthBadge").className = "status offline";
    }
}

async function loadInventory() {
    try {
        const { data } = await request("/products");

        const products = data.products || [];

        const previousSelection = $("productSelect").value;

        $("inventory").innerHTML = products.map(product => `
            <article class="product">
                <span class="product-id">
                    PRODUCT #${escapeHTML(product.id)}
                </span>

                <h3>${escapeHTML(product.name)}</h3>

                <div class="price">
                    ${money(product.price)}
                </div>

                <div class="stock">
                    <span>Available inventory</span>
                    <strong class="green">
                        ${escapeHTML(product.quantity)} units
                    </strong>
                </div>

                <div class="progress">
                    <div style="width:${
                        Math.max(0, Math.min(
                            100, Number(product.quantity)
                        ))
                    }%"></div>
                </div>
            </article>
        `).join("");

        $("productSelect").innerHTML = products.map(product => `
            <option value="${escapeHTML(product.id)}">
                ${escapeHTML(product.name)}
            </option>
        `).join("");

        if (products.some(
            p => String(p.id) === previousSelection
        )) {
            $("productSelect").value = previousSelection;
        }

    } catch (error) {
        $("inventory").textContent =
            "Unable to load inventory: " + error.message;
    }
}

async function loadCacheStats() {
    try {
        const { data } = await request("/cache/stats");

        $("cacheHits").textContent = data.hits;
        $("cacheMisses").textContent = data.misses;
        $("cacheErrors").textContent = data.errors;

        const rate = Number(data.hitRatePercent || 0);

        $("cacheRate").textContent = rate.toFixed(1) + "%";

        $("cacheBar").style.width =
            Math.max(0, Math.min(100, rate)) + "%";

    } catch {
        $("cacheRate").textContent = "Unavailable";
    }
}

async function previewAllocation() {
    const productId = Number($("productSelect").value);
    const quantity = Number($("quantity").value);
    const result = $("allocationResult");

    if (!Number.isInteger(productId) || productId <= 0 ||
        !Number.isInteger(quantity) || quantity <= 0 ||
        quantity > 100000) {

        result.textContent = "Enter a valid product and quantity.";
        return;
    }

    $("allocateButton").disabled = true;
    result.textContent = "Calculating allocation...";

    try {
        const { data } = await request(
            "/warehouses/allocate",
            {
                method: "POST",
                headers: {
                    "Content-Type": "application/json"
                },
                body: JSON.stringify({
                    productId,
                    quantity
                })
            }
        );

        const allocations = data.allocations || [];

        if (!allocations.length) {
            result.textContent =
                JSON.stringify(data, null, 2);
            return;
        }

        const rows = allocations.map(allocation => `
            <div class="result-row">
                <span>
                    ${escapeHTML(
                        allocation.warehouseName ||
                        "Warehouse " + allocation.warehouseId
                    )}
                    (${escapeHTML(allocation.distanceKm)} km)
                </span>

                <strong class="green">
                    ${escapeHTML(allocation.quantity)} units
                </strong>
            </div>
        `).join("");

        const cost = data.totalCostScore ??
            allocations.reduce((sum, item) =>
                sum + Number(item.quantity) *
                Number(item.distanceKm), 0);

        result.innerHTML = `
            <strong class="green">
                Allocation calculated
            </strong>

            ${rows}

            <div class="result-row">
                <span>Total cost score</span>
                <strong>${escapeHTML(cost)} unit-km</strong>
            </div>

            <p class="muted">
                Preview only. Inventory remains unchanged.
            </p>
        `;

    } catch (error) {
        result.textContent = error.message;

    } finally {
        $("allocateButton").disabled = false;
    }
}

async function testCache() {
    const productId = Number($("productSelect").value);
    const result = $("cacheResult");

    if (!Number.isInteger(productId) || productId <= 0) {
        result.textContent = "Select a product first.";
        return;
    }

    $("cacheButton").disabled = true;

    result.textContent = "Performing repeated lookups...";

    try {
        const results = [];

        for (let i = 0; i < 3; i++) {
            const start = performance.now();

            const response = await request(
                `/products/${productId}`
            );

            results.push({
                cache: response.cache || "Unknown",
                duration: (performance.now() - start).toFixed(1)
            });

            await new Promise(resolve =>
                setTimeout(resolve, 350)
            );
        }

        result.innerHTML = results.map((item, index) => `
            <div class="result-row">
                <span>Request ${index + 1}</span>
                <strong>
                    ${escapeHTML(item.cache)}
                    · ${escapeHTML(item.duration)} ms
                </strong>
            </div>
        `).join("");

        await loadCacheStats();

    } catch (error) {
        result.textContent = error.message;

    } finally {
        $("cacheButton").disabled = false;
    }
}

$("refreshButton").addEventListener("click", async () => {
    await loadInventory();
    await loadCacheStats();
});

$("allocateButton").addEventListener(
    "click", previewAllocation
);

$("cacheButton").addEventListener(
    "click", testCache
);

async function initialize() {
    await checkHealth();
    await loadInventory();
    await loadCacheStats();
}

initialize();

setInterval(checkHealth, 15000);
setInterval(loadCacheStats, 15000);