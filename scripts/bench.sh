#!/bin/bash
# OrnithEngine – Performance Benchmark Suite
set -e

RESULTS="/results"
mkdir -p "$RESULTS"

echo "=========================================="
echo " OrnithEngine Benchmark Suite v1.0"
echo "=========================================="

# FPS Benchmark
if [ -f "build/bin/character7" ]; then
    echo "[BENCH] character7 FPS..."
    for i in 1 2 3; do
        timeout 10 ./build/bin/character7 --benchmark 2>&1 | tee -a "$RESULTS/fps_$i.txt"
    done
fi

# Physics Benchmark
if [ -f "build/bin/engine_test" ]; then
    echo "[BENCH] Physics Tests..."
    ./build/bin/engine_test --benchmark 2>&1 | tee "$RESULTS/physics.txt"
fi

echo "=========================================="
echo " Results saved to $RESULTS"
echo "=========================================="
