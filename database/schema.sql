
-- =============================================
-- ScaleCart Database Schema
-- PostgreSQL 16
-- =============================================

BEGIN;

-- 1. Products table

CREATE TABLE products (
    product_id INTEGER PRIMARY KEY
        CHECK (product_id > 0),

    name VARCHAR(150) NOT NULL
        CHECK (length(trim(name)) > 0),

    price_in_paise BIGINT NOT NULL
        CHECK (price_in_paise >= 0),

    created_at TIMESTAMPTZ NOT NULL
        DEFAULT CURRENT_TIMESTAMP
);


-- 2. Warehouses table

CREATE TABLE warehouses (
    warehouse_id INTEGER PRIMARY KEY
        CHECK (warehouse_id > 0),

    name VARCHAR(150) NOT NULL
        CHECK (length(trim(name)) > 0),

    distance_km INTEGER NOT NULL
        CHECK (distance_km >= 0)
);


-- 3. Warehouse inventory table

CREATE TABLE warehouse_stock (
    warehouse_id INTEGER NOT NULL,

    product_id INTEGER NOT NULL,

    quantity INTEGER NOT NULL
        CHECK (quantity >= 0),

    PRIMARY KEY (warehouse_id, product_id),

    FOREIGN KEY (warehouse_id)
        REFERENCES warehouses(warehouse_id),

    FOREIGN KEY (product_id)
        REFERENCES products(product_id)
);


-- 4. Orders table

CREATE TABLE orders (
    order_id BIGINT
        GENERATED ALWAYS AS IDENTITY
        (START WITH 1001)
        PRIMARY KEY,

    total_amount_in_paise BIGINT NOT NULL
        CHECK (total_amount_in_paise >= 0),

    status VARCHAR(20) NOT NULL
        DEFAULT 'PENDING'
        CHECK (
            status IN (
                'PENDING',
                'CONFIRMED',
                'SHIPPED',
                'DELIVERED',
                'CANCELLED'
            )
        ),

    created_at TIMESTAMPTZ NOT NULL
        DEFAULT CURRENT_TIMESTAMP
);


-- 5. Order items table

CREATE TABLE order_items (
    order_item_id BIGINT
        GENERATED ALWAYS AS IDENTITY
        PRIMARY KEY,

    order_id BIGINT NOT NULL
        REFERENCES orders(order_id),

    product_id INTEGER NOT NULL
        REFERENCES products(product_id),

    quantity INTEGER NOT NULL
        CHECK (quantity > 0),

    unit_price_in_paise BIGINT NOT NULL
        CHECK (unit_price_in_paise >= 0),

    UNIQUE (order_id, product_id)
);


-- 6. Warehouse allocations table

CREATE TABLE allocations (
    allocation_id BIGINT
        GENERATED ALWAYS AS IDENTITY
        PRIMARY KEY,

    order_item_id BIGINT NOT NULL
        REFERENCES order_items(order_item_id),

    warehouse_id INTEGER NOT NULL
        REFERENCES warehouses(warehouse_id),

    allocated_quantity INTEGER NOT NULL
        CHECK (allocated_quantity > 0),

    distance_km INTEGER NOT NULL
        CHECK (distance_km >= 0),

    cost_score BIGINT
        GENERATED ALWAYS AS (
            allocated_quantity::BIGINT * distance_km
        ) STORED,

    UNIQUE (order_item_id, warehouse_id)
);


-- =============================================
-- Database Indexes
-- =============================================

CREATE INDEX idx_warehouse_stock_product
    ON warehouse_stock (product_id);

CREATE INDEX idx_orders_created_at
    ON orders (created_at DESC);

CREATE INDEX idx_order_items_product
    ON order_items (product_id);

CREATE INDEX idx_allocations_warehouse
    ON allocations (warehouse_id);

CREATE INDEX idx_orders_status_created
    ON orders (status, created_at DESC);

COMMIT;
