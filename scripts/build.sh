#!/usr/bin/env bash

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

cd "$ROOT_DIR"

echo "Building WebAssembly..."

emcmake cmake -S . -B build-wasm \
    -DCMAKE_BUILD_TYPE=Release

cmake --build build-wasm --parallel

echo "Preparing distribution..."

rm -rf "$ROOT_DIR/dist"

mkdir -p dist/build-wasm

echo "Compiling TypeScript..."

npm run build:types

echo "Copying WebAssembly artifacts..."

cp build-wasm/corrupt.mjs dist/build-wasm/
cp build-wasm/corrupt.wasm dist/build-wasm/
cp build-wasm/corrupt.d.mts dist/build-wasm/

echo "Distribution build complete."
