# ============================================================
# OrnithEngine – Multi-Version Build System
# ============================================================
# Usage:
#   docker compose build engine-release   # Release build
#   docker compose build engine-debug     # Debug + ASAN
#   docker compose run --rm engine-test   # Run unit tests
#   docker compose run --rm engine-bench  # Performance benchmark
# ============================================================

FROM ubuntu:24.04 AS base

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    git \
    libgl1-mesa-dev \
    libglfw3-dev \
    libglew-dev \
    libglm-dev \
    libxrandr-dev \
    libxinerama-dev \
    libxcursor-dev \
    libxi-dev \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /engine

# ============================================================
# Version 1.0 – Core + ECS + Profiler + Physics
# ============================================================
FROM base AS v1.0
COPY . .
RUN cmake -B build -DCMAKE_BUILD_TYPE=Release && \
    cmake --build build --config Release

# ============================================================
# Version 1.1 – + Audio (miniaudio)
# ============================================================
FROM base AS v1.1
RUN apt-get update && apt-get install -y --no-install-recommends \
    libasound2-dev \
    && rm -rf /var/lib/apt/lists/*
COPY . .
RUN cmake -B build -DCMAKE_BUILD_TYPE=Release && \
    cmake --build build --config Release

# ============================================================
# Debug Build (ASAN)
# ============================================================
FROM base AS debug
COPY . .
RUN cmake -B build -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_FLAGS="-fsanitize=address -fno-omit-frame-pointer" \
    -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address" && \
    cmake --build build --config Debug

# ============================================================
# Test Runner
# ============================================================
FROM v1.0 AS test
CMD ["build/engine_test"]

# ============================================================
# Benchmark
# ============================================================
FROM v1.0 AS bench
RUN apt-get update && apt-get install -y --no-install-recommends \
    mesa-utils \
    glmark2 \
    && rm -rf /var/lib/apt/lists/*
COPY scripts/bench.sh /bench.sh
CMD ["bash", "/bench.sh"]
