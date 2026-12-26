import assert from "node:assert/strict";
import { test, before } from "node:test";

import { createTestContext } from "./helpers.mjs";

let context;

before(async () => {
  context = await createTestContext();
});

test("initializes the WASM module", () => {
  assert.equal(typeof context.corrupt.runPipeline, "function");
  assert.equal(typeof context.corrupt.wasm.Image, "function");
  assert.equal(typeof context.corrupt.wasm.runPipeline, "function");
});

test("empty pipeline preserves encoded bytes", () => {
  const { corrupt, bytes } = context;

  const result = corrupt.runPipeline(bytes, []);

  assert.equal(result.type, "encoded");
  assert.deepEqual(result.data, bytes);
  assert.notEqual(result.data, bytes);
});

test("decodes PNG into RGBA pixels", () => {
  const { corrupt, bytes, pixels, width, height } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
  ]);

  assert.equal(result.type, "decoded");
  assert.equal(result.width, width);
  assert.equal(result.height, height);
  assert.deepEqual(result.data, pixels);
});

test("inverts RGB while preserving alpha", () => {
  const { corrupt, bytes } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "invert" },
  ]);

  assert.equal(result.type, "decoded");

  assert.deepEqual(
    result.data,
    new Uint8Array([
      0, 255, 255, 255,
      255,   0, 255, 128,
      255, 255,   0,  64,
      127, 127, 127, 255,
    ]),
  );
});

test("applies default effect parameters", () => {
  const { corrupt, bytes } = context;

  const implicit = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "flip-bits" },
  ]);

  const explicit = corrupt.runPipeline(bytes, [
    { type: "decode" },
    {
      type: "flip-bits",
      probability: 0.02,
      seed: 58,
    },
  ]);

  assert.deepEqual(implicit, explicit);
});

test("preserves explicit zero probability", () => {
  const { corrupt, bytes, pixels } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    {
      type: "flip-bits",
      probability: 0,
      seed: 58,
    },
  ]);

  assert.equal(result.type, "decoded");
  assert.deepEqual(result.data, pixels);
});

test("supports lossless PNG round trips", () => {
  const { corrupt, bytes, pixels, width, height } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "encode", format: "png" },
    { type: "decode" },
  ]);

  assert.equal(result.type, "decoded");
  assert.equal(result.width, width);
  assert.equal(result.height, height);
  assert.deepEqual(result.data, pixels);
});

test("rejects invalid representation transitions", () => {
  const { corrupt, bytes } = context;

  assert.throws(() =>
    corrupt.runPipeline(bytes, [
      { type: "invert" },
    ]),
  );
});

test("rejects invalid effect parameters", () => {
  const { corrupt, bytes } = context;

  assert.throws(() =>
    corrupt.runPipeline(bytes, [
      { type: "decode" },
      {
        type: "flip-bits",
        probability: 1.5,
        seed: 58,
      },
    ]),
  );
});
