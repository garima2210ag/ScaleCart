
-- =============================================
-- ScaleCart Request Idempotency
-- PostgreSQL 16
-- =============================================

BEGIN;

CREATE TABLE public.idempotency_keys (

    idempotency_key VARCHAR(128)
        PRIMARY KEY,

    product_id INTEGER NOT NULL
        CHECK (product_id > 0),

    quantity INTEGER NOT NULL
        CHECK (quantity > 0),

    response JSONB,

    created_at TIMESTAMPTZ NOT NULL
        DEFAULT CURRENT_TIMESTAMP,

    completed_at TIMESTAMPTZ,

    CONSTRAINT valid_idempotency_key
        CHECK (
            length(trim(idempotency_key)) > 0
        ),

    CONSTRAINT valid_idempotency_response
        CHECK (
            (
                response IS NULL
                AND completed_at IS NULL
            )
            OR
            (
                response IS NOT NULL
                AND completed_at IS NOT NULL
                AND jsonb_typeof(response) = 'object'
            )
        )
);

-- Support future retention and cleanup operations.

CREATE INDEX idx_idempotency_created_at
    ON public.idempotency_keys (created_at);

-- Application role permissions.

GRANT SELECT, INSERT, UPDATE
ON TABLE public.idempotency_keys
TO scalecart_app;

COMMIT;
