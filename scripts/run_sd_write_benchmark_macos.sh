#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TARGET_DIR="${1:-/Volumes/SD_EGO}"
AUDIO_INPUT="${2:-}"
SOX_INPUT="${3:-}"
QT_PREFIX="${QT_PREFIX:-$HOME/Qt/6.7.3/macos}"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build-sd-write-benchmark}"
SIZE_MIB="${SIZE_MIB:-256}"
REPEATS="${REPEATS:-2}"
ARCH="$(uname -m)"

if [[ ! -d "$TARGET_DIR" ]]; then
    echo "SD volume/directory does not exist: $TARGET_DIR" >&2
    exit 2
fi

if [[ -n "$AUDIO_INPUT" && ! -f "$AUDIO_INPUT" ]]; then
    echo "Audio input file does not exist: $AUDIO_INPUT" >&2
    exit 2
fi

if [[ -n "$SOX_INPUT" && ! -f "$SOX_INPUT" ]]; then
    echo "SoX input file does not exist: $SOX_INPUT" >&2
    exit 2
fi

if ! command -v cmake >/dev/null 2>&1; then
    echo "CMake is required. Install it and try again." >&2
    exit 2
fi

CMAKE_ARGS=(
    -S "$REPO_ROOT"
    -B "$BUILD_DIR"
    -DBUILD_TESTING=ON
    -DEGOGIG_BUILD_CONVERTER=ON
    -DEGOGIG_ENABLE_RELEASE_PACKAGING=OFF
    -DCMAKE_BUILD_TYPE=Release
    "-DCMAKE_OSX_ARCHITECTURES=$ARCH"
)

if [[ -d "$QT_PREFIX" ]]; then
    CMAKE_ARGS+=("-DCMAKE_PREFIX_PATH=$QT_PREFIX")
fi

echo "Configuring Qt benchmark..."
cmake "${CMAKE_ARGS[@]}"

echo "Building sd_write_benchmark..."
cmake --build "$BUILD_DIR" --target sd_write_benchmark --config Release --parallel

echo "Running the local smoke test before touching the SD card..."
ctest --test-dir "$BUILD_DIR" -C Release -R "^sd_write_benchmark_smoke$" --output-on-failure

BENCHMARK="$BUILD_DIR/MainApplication/tests/sd_write_benchmark"
if [[ ! -x "$BENCHMARK" ]]; then
    BENCHMARK="$BUILD_DIR/MainApplication/tests/Release/sd_write_benchmark"
fi
if [[ ! -x "$BENCHMARK" ]]; then
    echo "Benchmark executable not found in the build output." >&2
    exit 2
fi

BENCHMARK_ARGS=(
    --target-dir "$TARGET_DIR"
    --size-mib "$SIZE_MIB"
    --repeats "$REPEATS"
)

if [[ -n "$AUDIO_INPUT" ]]; then
    BENCHMARK_ARGS+=(--audio-input "$AUDIO_INPUT")
fi

if [[ -n "$SOX_INPUT" ]]; then
    BENCHMARK_ARGS+=(--sox-input "$SOX_INPUT")
fi

echo
echo "Starting benchmark on: $TARGET_DIR"
exec "$BENCHMARK" "${BENCHMARK_ARGS[@]}"
