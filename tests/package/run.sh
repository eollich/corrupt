#!/usr/bin/env bash

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT_DIR"

TEST_DIR="$(mktemp -d)"
trap 'rm -rf "$TEST_DIR"' EXIT

echo "Building distribution..."
npm run build

echo "Packing distribution..."
PACKAGE_NAME="$(npm pack --pack-destination "$TEST_DIR" --silent)"
PACKAGE_PATH="$TEST_DIR/$PACKAGE_NAME"

echo "Creating isolated consumer project..."
mkdir -p "$TEST_DIR/consumer"

cp tests/package/consumer.test.mjs "$TEST_DIR/consumer/"
cp tests/package/consumer.ts "$TEST_DIR/consumer/"

cd "$TEST_DIR/consumer"

printf '{"name":"corrupt-consumer","private":true,"type":"module"}\n' \
  > package.json

echo "Installing package..."
npm install "$PACKAGE_PATH" \
  --ignore-scripts \
  --no-audit \
  --no-fund

echo "Running consumer runtime tests..."
node --test consumer.test.mjs

echo "Running consumer TypeScript checks..."
"$ROOT_DIR/node_modules/.bin/tsc" \
  --ignoreConfig \
  --target ES2022 \
  --module NodeNext \
  --moduleResolution NodeNext \
  --strict \
  --verbatimModuleSyntax \
  --noEmit \
  consumer.ts

echo "Package consumer tests passed."
