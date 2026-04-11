FROM node:20-bookworm-slim AS frontend-build
WORKDIR /src/frontend
COPY frontend/package.json frontend/package-lock.json ./
RUN npm ci
COPY frontend/ ./
RUN npm run build

FROM debian:trixie-slim AS backend-build
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        ninja-build \
        pkg-config \
        libdrogon-dev \
        libjsoncpp-dev \
        uuid-dev \
        zlib1g-dev \
        libpq-dev \
        default-libmysqlclient-dev \
        libbrotli-dev \
        libhiredis-dev \
        libyaml-cpp-dev \
        libssl-dev \
        libsqlite3-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src/backend
COPY backend/CMakeLists.txt ./
COPY backend/src ./src
RUN cmake -S /src/backend -B /tmp/backend-build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build /tmp/backend-build

FROM debian:trixie-slim AS runtime
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        libdrogon1t64 \
        libsqlite3-0 \
        libssl3t64 \
        ca-certificates \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY --from=backend-build /tmp/backend-build/endorium-vote-backend ./endorium-vote-backend
COPY --from=frontend-build /src/frontend/dist ./public
RUN mkdir -p /app/storage/uploads
EXPOSE 8080
ENTRYPOINT ["/app/endorium-vote-backend"]