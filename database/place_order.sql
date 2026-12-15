
-- =============================================
-- ScaleCart Transactional Order Processing
-- PostgreSQL 16
-- =============================================

CREATE OR REPLACE FUNCTION public.place_order(
    p_product_id INTEGER,
    p_quantity INTEGER
)
RETURNS JSONB

LANGUAGE plpgsql
VOLATILE
SECURITY INVOKER
SET search_path = pg_catalog, public

AS $$

DECLARE

    v_product_name TEXT;
    v_price BIGINT;
    v_available_stock BIGINT;
    v_remaining INTEGER;
    v_allocated INTEGER;

    v_order_id BIGINT;
    v_order_item_id BIGINT;
    v_total_amount BIGINT;

    v_warehouse RECORD;

    v_allocations JSONB := '[]'::JSONB;
    v_total_cost BIGINT := 0;

BEGIN

    -- 1. Validate order input

    IF p_product_id IS NULL
        OR p_product_id <= 0
        OR p_quantity IS NULL
        OR p_quantity <= 0
    THEN

        RETURN jsonb_build_object(
            'success', false,
            'error', 'INVALID_INPUT',
            'message', 'Invalid product ID or quantity'
        );

    END IF;


    -- 2. Retrieve product information

    SELECT name, price_in_paise
    INTO v_product_name, v_price
    FROM products
    WHERE product_id = p_product_id
    FOR SHARE;

    IF NOT FOUND THEN

        RETURN jsonb_build_object(
            'success', false,
            'error', 'PRODUCT_NOT_FOUND',
            'message', 'Product not found'
        );

    END IF;


    -- 3. Lock inventory rows
    -- Consistent locking order reduces deadlock risk

    PERFORM ws.warehouse_id
    FROM warehouse_stock ws
    WHERE ws.product_id = p_product_id
    ORDER BY ws.warehouse_id
    FOR UPDATE OF ws;


    -- 4. Calculate available inventory

    SELECT COALESCE(SUM(quantity), 0)
    INTO v_available_stock
    FROM warehouse_stock
    WHERE product_id = p_product_id;


    -- 5. Prevent overselling

    IF v_available_stock < p_quantity THEN

        RETURN jsonb_build_object(
            'success', false,
            'error', 'INSUFFICIENT_STOCK',
            'message', 'Insufficient inventory',
            'availableStock', v_available_stock
        );

    END IF;


    -- 6. Prevent integer overflow

    IF v_price >
        9223372036854775807::BIGINT / p_quantity
    THEN

        RETURN jsonb_build_object(
            'success', false,
            'error', 'AMOUNT_OVERFLOW',
            'message', 'Order amount exceeds supported limit'
        );

    END IF;

    v_total_amount := v_price * p_quantity;


    -- 7. Create order record

    INSERT INTO orders (
        total_amount_in_paise,
        status
    )
    VALUES (
        v_total_amount,
        'CONFIRMED'
    )
    RETURNING order_id INTO v_order_id;


    -- 8. Create order item

    INSERT INTO order_items (
        order_id,
        product_id,
        quantity,
        unit_price_in_paise
    )
    VALUES (
        v_order_id,
        p_product_id,
        p_quantity,
        v_price
    )
    RETURNING order_item_id
    INTO v_order_item_id;


    -- 9. Allocate nearest warehouses first

    v_remaining := p_quantity;

    FOR v_warehouse IN

        SELECT
            ws.warehouse_id,
            w.name AS warehouse_name,
            w.distance_km,
            ws.quantity

        FROM warehouse_stock ws

        JOIN warehouses w
            ON w.warehouse_id = ws.warehouse_id

        WHERE ws.product_id = p_product_id
            AND ws.quantity > 0

        ORDER BY
            w.distance_km ASC,
            ws.warehouse_id ASC

    LOOP

        EXIT WHEN v_remaining = 0;

        v_allocated := LEAST(
            v_remaining,
            v_warehouse.quantity
        );


        -- 10. Deduct warehouse inventory

        UPDATE warehouse_stock

        SET quantity = quantity - v_allocated

        WHERE warehouse_id =
            v_warehouse.warehouse_id

        AND product_id = p_product_id;


        -- 11. Record warehouse allocation

        INSERT INTO allocations (
            order_item_id,
            warehouse_id,
            allocated_quantity,
            distance_km
        )
        VALUES (
            v_order_item_id,
            v_warehouse.warehouse_id,
            v_allocated,
            v_warehouse.distance_km
        );


        -- 12. Calculate allocation cost score

        v_total_cost := v_total_cost
            + v_allocated::BIGINT
            * v_warehouse.distance_km;


        -- 13. Build allocation response

        v_allocations := v_allocations
            || jsonb_build_array(
                jsonb_build_object(
                    'warehouseId',
                    v_warehouse.warehouse_id,

                    'warehouseName',
                    v_warehouse.warehouse_name,

                    'quantity',
                    v_allocated,

                    'distanceKm',
                    v_warehouse.distance_km,

                    'costScore',
                    v_allocated::BIGINT
                    * v_warehouse.distance_km
                )
            );

        v_remaining :=
            v_remaining - v_allocated;

    END LOOP;


    -- 14. Ensure complete fulfillment
    -- Unexpected failure rolls back the operation

    IF v_remaining <> 0 THEN

        RAISE EXCEPTION
            'Incomplete warehouse allocation';

    END IF;


    -- 15. Return successful order response

    RETURN jsonb_build_object(

        'success', true,

        'message',
        'Order placed successfully',

        'order', jsonb_build_object(

            'orderId', v_order_id,

            'productId', p_product_id,

            'productName', v_product_name,

            'quantity', p_quantity,

            'totalAmountInPaise',
            v_total_amount,

            'totalAmount',
            v_total_amount::NUMERIC / 100,

            'status', 'CONFIRMED'
        ),

        'remainingStock',
        v_available_stock - p_quantity,

        'warehousesUsed',
        jsonb_array_length(v_allocations),

        'totalCostScore',
        v_total_cost,

        'costUnit',
        'unit-km',

        'allocations',
        v_allocations
    );

END;

$$;
