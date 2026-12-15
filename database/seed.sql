
-- =============================================
-- ScaleCart Initial Seed Data
-- PostgreSQL 16
-- =============================================

BEGIN;

-- 1. Insert initial products

INSERT INTO products (
    product_id,
    name,
    price_in_paise
)
VALUES
    (101, 'Headphones', 199900),
    (102, 'Keyboard', 149900),
    (103, 'Mouse', 79900);


-- 2. Insert warehouses

INSERT INTO warehouses (
    warehouse_id,
    name,
    distance_km
)
VALUES
    (1, 'Warehouse A', 10),
    (2, 'Warehouse B', 25),
    (3, 'Warehouse C', 60);


-- 3. Insert warehouse inventory

INSERT INTO warehouse_stock (
    warehouse_id,
    product_id,
    quantity
)
VALUES

    -- Warehouse A
    (1, 101, 5),
    (1, 102, 15),
    (1, 103, 20),

    -- Warehouse B
    (2, 101, 20),
    (2, 102, 25),
    (2, 103, 30),

    -- Warehouse C
    (3, 101, 50),
    (3, 102, 40),
    (3, 103, 60);

COMMIT;
