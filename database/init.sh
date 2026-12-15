#!/bin/bash

set -euo pipefail

: "${SCALECART_DB_PASSWORD:?Application password required}"

echo "Initializing ScaleCart database..."

psql -v ON_ERROR_STOP=1 \
    --username "$POSTGRES_USER" \
    --dbname "$POSTGRES_DB" \
    --set=app_password="$SCALECART_DB_PASSWORD" <<'SQL'

CREATE ROLE scalecart_app
WITH LOGIN
NOSUPERUSER
NOCREATEDB
NOCREATEROLE
PASSWORD :'app_password';

SQL

for file in \
    schema.sql \
    seed.sql \
    place_order.sql \
    permissions.sql \
    idempotency.sql \
    place_order_idempotent.sql
do
    echo "Executing $file..."

    psql -v ON_ERROR_STOP=1 \
        --username "$POSTGRES_USER" \
        --dbname "$POSTGRES_DB" \
        --file "/opt/scalecart/database/$file"
done

echo "ScaleCart database initialized successfully."