#!/usr/bin/env bash

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

cd "$ROOT_DIR"

TEST_DIR="$(mktemp -d)"
trap 'rm -rf "$TEST_DIR"' EXIT

emcmake cmake -S . -B build-wasm \
	-DCMAKE_BUILD_TYPE=Release

cmake --build build-wasm --parallel

mkdir -p "$TEST_DIR/typescript"
mkdir -p "$TEST_DIR/build-wasm"
mkdir -p "$TEST_DIR/tests/wasm"

printf '{"type":"module"}\n' >"$TEST_DIR/package.json"

tsc --strict \
	--target ES2022 \
	--module ESNext \
	--moduleResolution bundler \
	--rootDir typescript \
	--outDir "$TEST_DIR/typescript" \
	typescript/index.ts

cp build-wasm/corrupt.mjs "$TEST_DIR/build-wasm/"
cp build-wasm/corrupt.wasm "$TEST_DIR/build-wasm/"

cp tests/wasm/*.mjs "$TEST_DIR/tests/wasm/"

node --test "$TEST_DIR/tests/wasm/"*.test.mjs
