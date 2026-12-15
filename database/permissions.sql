
-- ScaleCart database permissions
-- Execute as the database administrator.
-- The scalecart_app role must already exist.

BEGIN;

-- Restrict database-level privileges.
GRANT CONNECT ON DATABASE scalecart TO scalecart_app;

-- Allow access to the application schema.
GRANT USAGE ON SCHEMA public TO scalecart_app;

-- Product management permissions.
GRANT SELECT, INSERT
ON TABLE public.products
TO scalecart_app;

-- Warehouse retrieval permissions.
GRANT SELECT
ON TABLE public.warehouses
TO scalecart_app;

-- Inventory management permissions.
GRANT SELECT, INSERT, UPDATE
ON TABLE public.warehouse_stock
TO scalecart_app;

-- Order processing permissions.
GRANT SELECT, INSERT
ON TABLE public.orders,
         public.order_items,
         public.allocations
TO scalecart_app;

-- Required for row-level locking of products.
GRANT UPDATE
ON TABLE public.products
TO scalecart_app;

-- Allow generated identity values.
GRANT USAGE, SELECT
ON ALL SEQUENCES IN SCHEMA public
TO scalecart_app;

-- Restrict transactional function execution.
REVOKE ALL
ON FUNCTION public.place_order(INTEGER, INTEGER)
FROM PUBLIC;

GRANT EXECUTE
ON FUNCTION public.place_order(INTEGER, INTEGER)
TO scalecart_app;

COMMIT;
