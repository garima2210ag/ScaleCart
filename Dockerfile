FROM ubuntu:24.04 AS builder

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    ninja-build \
    git \
    ca-certificates \
    libjsoncpp-dev \
    uuid-dev \
    zlib1g-dev \
    libssl-dev \
    libpq-dev \
    libhiredis-dev \
    librabbitmq-dev \
    libbrotli-dev \
    && rm -rf /var/lib/apt/lists/*

RUN git clone --recursive --depth 1 \
    --branch v1.9.14 \
    https://github.com/drogonframework/drogon.git /tmp/drogon

RUN cmake -S /tmp/drogon -B /tmp/drogon/build \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_EXAMPLES=OFF \
    -DBUILD_TESTING=OFF \
    && cmake --build /tmp/drogon/build -j2 \
    && cmake --install /tmp/drogon/build

WORKDIR /app

COPY . .

RUN cmake -S . -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build \
       --target scalecart_api scalecart_worker scalecart_publisher \
       -j2

FROM ubuntu:24.04

RUN apt-get update && apt-get install -y \
    libjsoncpp25 \
    libuuid1 \
    zlib1g \
    libssl3t64 \
    libpq5 \
    libhiredis1.1.0 \
    librabbitmq4 \
    libbrotli1 \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

COPY --from=builder /usr/local/lib/ /usr/local/lib/

RUN ldconfig

WORKDIR /app

COPY --from=builder /app/build/scalecart_api .
COPY --from=builder /app/build/scalecart_worker .
COPY --from=builder /app/build/scalecart_publisher .

RUN useradd --system --create-home scalecart \
    && chown -R scalecart:scalecart /app

USER scalecart

EXPOSE 8080

CMD ["./scalecart_api"]