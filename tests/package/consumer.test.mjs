import assert from "node:assert/strict";
import { test } from "node:test";
import { readFile } from "node:fs/promises";

import {
  createCorrupt,
  DEFAULT_SEED,
  EFFECT_DEFAULTS,
  ENCODING_DEFAULTS,
  normalizeStep,
  normalizePipeline,
} from "corrupt";

function verifyInstance(corrupt) {
  const input = new Uint8Array([0, 1, 2, 255]);

  const result = corrupt.runPipeline(input, [
    {
      type: "flip-encoded-bits",
      probability: 1,
      seed: 58,
    },
  ]);

  assert.equal(result.type, "encoded");

  assert.deepEqual(result.data, new Uint8Array([255, 254, 253, 0]));

  assert.deepEqual(input, new Uint8Array([0, 1, 2, 255]));
}

test("exports the public initialization function", () => {
  assert.equal(typeof createCorrupt, "function");
});

test("exports public default values", () => {
  assert.equal(DEFAULT_SEED, 58);

  assert.equal(EFFECT_DEFAULTS["flip-bits"].seed, 58);

  assert.equal(ENCODING_DEFAULTS.jpeg.quality, 90);
});

test("exports pipeline normalization utilities", () => {
  assert.deepEqual(normalizeStep({ type: "flip-bits" }), {
    type: "flip-bits",
    probability: 0.02,
    seed: 58,
  });

  assert.deepEqual(normalizePipeline([{ type: "invert" }]), [
    { type: "invert" },
  ]);
});

test("initializes from the installed package", async () => {
  const corrupt = await createCorrupt();

  verifyInstance(corrupt);
});

test("resolves the exported WASM asset", async () => {
  const wasmUrl = import.meta.resolve("corrupt/corrupt.wasm");

  const bytes = await readFile(new URL(wasmUrl));

  assert.ok(bytes.length > 8);

  assert.deepEqual(Array.from(bytes.subarray(0, 4)), [0x00, 0x61, 0x73, 0x6d]);

  assert.ok(WebAssembly.validate(bytes));
});

test("initializes using the exported WASM URL", async () => {
  const wasmUrl = import.meta.resolve("corrupt/corrupt.wasm");

  const corrupt = await createCorrupt({
    wasmUrl,
  });

  verifyInstance(corrupt);
});

test("initializes using the exported WASM binary", async () => {
  const wasmUrl = import.meta.resolve("corrupt/corrupt.wasm");

  const wasmBinary = await readFile(new URL(wasmUrl));

  const corrupt = await createCorrupt({
    wasmBinary,
    wasmUrl: "/nonexistent/corrupt.wasm",
  });

  verifyInstance(corrupt);
});

test("executes a decoded image pipeline", async () => {
  const corrupt = await createCorrupt();

  const pixels = new Uint8Array([255, 0, 0, 255, 0, 255, 0, 128]);

  const image = corrupt.wasm.Image.create(2, 1, pixels);

  try {
    const encoded = image.encodePng();

    try {
      const result = corrupt.runPipeline(encoded.data(), [
        { type: "decode" },
        { type: "invert" },
      ]);

      assert.equal(result.type, "decoded");
      assert.equal(result.width, 2);
      assert.equal(result.height, 1);

      assert.deepEqual(
        result.data,
        new Uint8Array([0, 255, 255, 255, 255, 0, 255, 128]),
      );
    } finally {
      encoded.delete();
    }
  } finally {
    image.delete();
  }
});

test("creates independent installed module instances", async () => {
  const first = await createCorrupt();
  const second = await createCorrupt();

  assert.notEqual(first.wasm, second.wasm);

  verifyInstance(first);
  verifyInstance(second);
});
