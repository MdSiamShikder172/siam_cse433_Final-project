
set -euo pipefail
cd "$(dirname "$0")"

IMG="${1:-demo.pgm}"
REPEATS="${2:-5}"

if command -v nvcc >/dev/null 2>&1 && command -v nvidia-smi >/dev/null 2>&1; then
    echo ">>> MODE: REAL NVIDIA CUDA GPU"
    make cuda
    ./benchmark_cuda "$IMG" "$REPEATS"
else
    echo ">>> MODE: CPU CUDA STUB (no NVIDIA GPU / nvcc - not a real GPU speedup)"
    make cuda-stub
    ./benchmark_cuda_stub "$IMG" "$REPEATS"
fi

echo ">>> results -> results_cuda.csv"
