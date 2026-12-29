import assert from "node:assert/strict";
import { test } from "node:test";
import { readFile } from "node:fs/promises";
import { fileURLToPath } from "node:url";

import { createCorrupt } from "../../typescript/index.js";

const WASM_URL = new URL("../../build-wasm/corrupt.wasm", import.meta.url);

const WASM_PATH = fileURLToPath(WASM_URL);

function verifyInstance(corrupt) {
  const result = corrupt.runPipeline(new Uint8Array([0, 1, 2, 255]), [
    {
      type: "flip-encoded-bits",
      probability: 1,
      seed: 58,
    },
  ]);

  assert.equal(result.type, "encoded");

  assert.deepEqual(result.data, new Uint8Array([255, 254, 253, 0]));
}

test("initializes without options", async () => {
  const corrupt = await createCorrupt();

  verifyInstance(corrupt);
});

test("initializes with empty options", async () => {
  const corrupt = await createCorrupt({});

  verifyInstance(corrupt);
});

test("initializes with an explicit WASM path", async () => {
  const corrupt = await createCorrupt({
    wasmUrl: WASM_PATH,
  });

  verifyInstance(corrupt);
});

test("initializes with a WASM URL object", async () => {
  const corrupt = await createCorrupt({
    wasmUrl: WASM_URL,
  });

  verifyInstance(corrupt);
});

test("initializes with a custom locateFile callback", async () => {
  const requestedPaths = [];

  const corrupt = await createCorrupt({
    locateFile(path, prefix) {
      requestedPaths.push(path);

      return path === "corrupt.wasm" ? WASM_PATH : prefix + path;
    },
  });

  assert.ok(requestedPaths.includes("corrupt.wasm"));

  verifyInstance(corrupt);
});

test("wasmUrl takes precedence over locateFile for WASM", async () => {
  const requestedPaths = [];

  const corrupt = await createCorrupt({
    wasmUrl: WASM_PATH,

    locateFile(path, prefix) {
      requestedPaths.push(path);

      return prefix + path;
    },
  });

  assert.ok(!requestedPaths.includes("corrupt.wasm"));

  verifyInstance(corrupt);
});

test("initializes with a preloaded Uint8Array binary", async () => {
  const wasmBinary = new Uint8Array(await readFile(WASM_URL));

  const corrupt = await createCorrupt({
    wasmBinary,
    wasmUrl: "/nonexistent/corrupt.wasm",
  });

  verifyInstance(corrupt);
});

test("initializes with a preloaded ArrayBuffer binary", async () => {
  const bytes = new Uint8Array(await readFile(WASM_URL));

  const corrupt = await createCorrupt({
    wasmBinary: bytes.buffer,
    wasmUrl: "/nonexistent/corrupt.wasm",
  });

  verifyInstance(corrupt);
});

test("does not modify initialization options", async () => {
  const locateFile = (path, prefix) => prefix + path;

  const options = Object.freeze({
    wasmUrl: WASM_PATH,
    locateFile,
  });

  const corrupt = await createCorrupt(options);

  assert.equal(options.wasmUrl, WASM_PATH);
  assert.equal(options.locateFile, locateFile);

  verifyInstance(corrupt);
});

test("rejects initialization with an invalid WASM binary", async () => {
  await assert.rejects(() =>
    createCorrupt({
      wasmBinary: new Uint8Array([0, 1, 2, 3]),
    }),
  );
});

test("remains usable after failed initialization", async () => {
  await assert.rejects(() =>
    createCorrupt({
      wasmBinary: new Uint8Array([0, 1, 2, 3]),
    }),
  );

  const corrupt = await createCorrupt();

  verifyInstance(corrupt);
});
