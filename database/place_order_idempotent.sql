
-- =============================================
-- ScaleCart Idempotent Order Processing
-- PostgreSQL 16
-- =============================================

BEGIN;

CREATE OR REPLACE FUNCTION public.place_order_idempotent(
    p_idempotency_key TEXT,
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

    v_inserted_rows INTEGER;

    v_existing_product_id INTEGER;
    v_existing_quantity INTEGER;
    v_existing_response JSONB;

    v_response JSONB;

BEGIN

    -- 1. Validate the idempotency key

    IF p_idempotency_key IS NULL
        OR length(p_idempotency_key) > 128
        OR length(trim(p_idempotency_key)) = 0
    THEN

        RETURN jsonb_build_object(
            'success', false,
            'error', 'INVALID_IDEMPOTENCY_KEY',
            'message', 'Invalid idempotency key'
        );

    END IF;


    -- 2. Validate order input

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


    -- 3. Atomically claim the idempotency key

    INSERT INTO public.idempotency_keys (
        idempotency_key,
        product_id,
        quantity
    )
    VALUES (
        p_idempotency_key,
        p_product_id,
        p_quantity
    )
    ON CONFLICT (idempotency_key)
    DO NOTHING;

    GET DIAGNOSTICS v_inserted_rows = ROW_COUNT;


    -- 4. Handle an existing idempotency key

    IF v_inserted_rows = 0 THEN

        SELECT
            product_id,
            quantity,
            response

        INTO
            v_existing_product_id,
            v_existing_quantity,
            v_existing_response

        FROM public.idempotency_keys

        WHERE idempotency_key = p_idempotency_key

        FOR UPDATE;


        IF NOT FOUND THEN

            RAISE EXCEPTION
                'Idempotency record unexpectedly missing';

        END IF;


        -- Reject reuse with a different payload

        IF v_existing_product_id <> p_product_id
            OR v_existing_quantity <> p_quantity
        THEN

            RETURN jsonb_build_object(
                'success', false,
                'error', 'IDEMPOTENCY_CONFLICT',
                'message',
                'Idempotency key already used with a different request'
            );

        END IF;


        -- Ensure the original response exists

        IF v_existing_response IS NULL THEN

            RAISE EXCEPTION
                'Incomplete idempotency record';

        END IF;


        -- Replay the original response

        RETURN v_existing_response
            || jsonb_build_object(
                'idempotentReplay', true
            );

    END IF;


    -- 5. Execute the existing transactional function

    v_response := public.place_order(
        p_product_id,
        p_quantity
    );


    -- 6. Persist the original response

    UPDATE public.idempotency_keys

    SET
        response = v_response,
        completed_at = clock_timestamp()

    WHERE idempotency_key = p_idempotency_key;


    -- 7. Return the original result

    RETURN v_response
        || jsonb_build_object(
            'idempotentReplay', false
        );

END;

$$;


-- Restrict function execution

REVOKE ALL
ON FUNCTION public.place_order_idempotent(
    TEXT,
    INTEGER,
    INTEGER
)
FROM PUBLIC;


GRANT EXECUTE
ON FUNCTION public.place_order_idempotent(
    TEXT,
    INTEGER,
    INTEGER
)
TO scalecart_app;

COMMIT;
