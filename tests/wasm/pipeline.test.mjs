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

// Decoded effects

test("flips all RGB bits at probability one", () => {
  const { corrupt, bytes } = context;

  const flipped = corrupt.runPipeline(bytes, [
    { type: "decode" },
    {
      type: "flip-bits",
      probability: 1,
      seed: 58,
    },
  ]);

  const inverted = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "invert" },
  ]);

  assert.deepEqual(flipped, inverted);
});

test("shifts red and blue channels", () => {
  const { corrupt, bytes } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "shift-rb", offset: 1 },
  ]);

  assert.equal(result.type, "decoded");

  assert.deepEqual(
    result.data,
    new Uint8Array([
        0,   0,   0, 255,
        0, 255,   0, 128,
      128,   0, 255,  64,
      128, 128, 255, 255,
    ]),
  );
});

test("zero channel offset preserves pixels", () => {
  const { corrupt, bytes, pixels } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "shift-rb", offset: 0 },
  ]);

  assert.deepEqual(result.data, pixels);
});

for (const direction of ["horizontal", "vertical", "both"]) {
  test(`supports ${direction} scanlines`, () => {
    const { corrupt, bytes, pixels, width, height } = context;

    const result = corrupt.runPipeline(bytes, [
      { type: "decode" },
      {
        type: "scanlines",
        probability: 1,
        maxOffset: 1,
        thickness: 1,
        seed: 58,
        direction,
      },
    ]);

    assert.equal(result.type, "decoded");
    assert.equal(result.width, width);
    assert.equal(result.height, height);
    assert.equal(result.data.length, pixels.length);
  });
}

test("zero scanline probability preserves pixels", () => {
  const { corrupt, bytes, pixels } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    {
      type: "scanlines",
      probability: 0,
      seed: 58,
    },
  ]);

  assert.deepEqual(result.data, pixels);
});

test("sorts pixels in ascending luminance order", () => {
  const { corrupt, bytes, pixels } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    {
      type: "pixel-sort",
      minLuma: 0,
      maxLuma: 255,
      ascending: true,
      direction: "horizontal",
    },
  ]);

  assert.equal(result.type, "decoded");
  assert.deepEqual(result.data, pixels);
});

test("sorts pixels in descending luminance order", () => {
  const { corrupt, bytes } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    {
      type: "pixel-sort",
      minLuma: 0,
      maxLuma: 255,
      ascending: false,
      direction: "horizontal",
    },
  ]);

  assert.equal(result.type, "decoded");

  assert.deepEqual(
    result.data,
    new Uint8Array([
      0, 255,   0, 128,
      255,   0,   0, 255,
      128, 128, 128, 255,
      0,   0, 255,  64,
    ]),
  );
});

// Raw encoded effects

test("flips encoded bits within a byte range", () => {
  const { corrupt } = context;

  const result = corrupt.runPipeline(
    new Uint8Array([0, 1, 2, 3, 4, 5]),
    [{
      type: "flip-encoded-bits",
      probability: 1,
      seed: 58,
      range: { begin: 2, end: 4 },
    }],
  );

  assert.equal(result.type, "encoded");

  assert.deepEqual(
    result.data,
    new Uint8Array([0, 1, 253, 252, 4, 5]),
  );
});

test("omitted byte range covers the entire buffer", () => {
  const { corrupt } = context;

  const result = corrupt.runPipeline(
    new Uint8Array([0, 1, 2, 255]),
    [{
      type: "flip-encoded-bits",
      probability: 1,
      seed: 58,
    }],
  );

  assert.deepEqual(
    result.data,
    new Uint8Array([255, 254, 253, 0]),
  );
});

test("replaces bytes only within the specified range", () => {
  const { corrupt } = context;

  const input = new Uint8Array(256).fill(100);

  const result = corrupt.runPipeline(input, [
    {
      type: "replace-bytes",
      probability: 1,
      seed: 58,
      range: { begin: 64, end: 192 },
    },
  ]);

  assert.equal(result.type, "encoded");
  assert.equal(result.data.length, input.length);

  assert.deepEqual(
    result.data.slice(0, 64),
    input.slice(0, 64),
  );

  assert.deepEqual(
    result.data.slice(192),
    input.slice(192),
  );

  assert.notDeepEqual(
    result.data.slice(64, 192),
    input.slice(64, 192),
  );
});

test("swaps blocks without changing buffer length", () => {
  const { corrupt } = context;

  const input = Uint8Array.from(
    { length: 256 },
    (_, i) => i,
  );

  const result = corrupt.runPipeline(input, [
    {
      type: "swap-blocks",
      blockSize: 16,
      count: 1,
      seed: 58,
    },
  ]);

  assert.equal(result.type, "encoded");
  assert.equal(result.data.length, input.length);
  assert.notDeepEqual(result.data, input);

  assert.deepEqual(
    result.data.slice().sort(),
    input.slice().sort(),
  );
});

test("duplicates blocks and increases buffer length", () => {
  const { corrupt } = context;

  const input = new Uint8Array(256);

  const result = corrupt.runPipeline(input, [
    {
      type: "duplicate-blocks",
      blockSize: 16,
      count: 2,
      seed: 58,
    },
  ]);

  assert.equal(result.type, "encoded");
  assert.equal(result.data.length, 288);
});

test("deletes blocks and decreases buffer length", () => {
  const { corrupt } = context;

  const input = new Uint8Array(256);

  const result = corrupt.runPipeline(input, [
    {
      type: "delete-blocks",
      blockSize: 16,
      count: 2,
      seed: 58,
    },
  ]);

  assert.equal(result.type, "encoded");
  assert.equal(result.data.length, 224);
});

// JPEG encoding

test("encodes a decoded image as JPEG", () => {
  const { corrupt, bytes } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "encode", format: "jpeg" },
  ]);

  assert.equal(result.type, "encoded");

  assert.deepEqual(
    result.data.slice(0, 2),
    new Uint8Array([0xff, 0xd8]),
  );

  assert.deepEqual(
    result.data.slice(-2),
    new Uint8Array([0xff, 0xd9]),
  );
});

test("uses the default JPEG quality", () => {
  const { corrupt, bytes } = context;

  const implicit = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "encode", format: "jpeg" },
  ]);

  const explicit = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "encode", format: "jpeg", quality: 90 },
  ]);

  assert.deepEqual(implicit, explicit);
});

test("supports JPEG encoding and decoding round trips", () => {
  const { corrupt, bytes, width, height } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "encode", format: "jpeg", quality: 90 },
    { type: "decode" },
  ]);

  assert.equal(result.type, "decoded");
  assert.equal(result.width, width);
  assert.equal(result.height, height);
  assert.equal(result.data.length, width * height * 4);

  for (let i = 3; i < result.data.length; i += 4) {
    assert.equal(result.data[i], 255);
  }
});

// JPEG-aware effects

for (const type of ["flip-jpeg-bits", "replace-jpeg-bytes"]) {
  test(`${type} preserves JPEG markers`, () => {
    const { corrupt } = context;

    const input = new Uint8Array([
      0xff, 0xd8,
      0xff, 0xda, 0x00, 0x02,
      0x12, 0x34,
      0xff, 0x00,
      0x56, 0x78,
      0xff, 0xd0,
      0x9a, 0xbc,
      0xff, 0xd9,
    ]);

    const result = corrupt.runPipeline(input, [
      {
        type,
        probability: 1,
        seed: 58,
      },
    ]);

    assert.equal(result.type, "encoded");
    assert.equal(result.data.length, input.length);

    const protectedIndices = [
      0, 1, 2, 3, 4, 5,
      8, 9, 12, 13, 16, 17,
    ];

    for (const index of protectedIndices) {
      assert.equal(result.data[index], input[index]);
    }

    const eligibleIndices = [6, 7, 10, 11, 14, 15];

    for (const index of eligibleIndices) {
      assert.notEqual(result.data[index], 0xff);
    }

    assert.notDeepEqual(result.data, input);
  });

  test(`${type} preserves bytes at probability zero`, () => {
    const { corrupt, bytes } = context;

    const jpeg = corrupt.runPipeline(bytes, [
      { type: "decode" },
      { type: "encode", format: "jpeg" },
    ]);

    const result = corrupt.runPipeline(jpeg.data, [
      {
        type,
        probability: 0,
        seed: 58,
      },
    ]);

    assert.deepEqual(result.data, jpeg.data);
  });
}

// Multi-stage pipelines

test("supports multiple representation transitions", () => {
  const { corrupt, bytes, pixels } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "invert" },
    { type: "encode", format: "png" },
    {
      type: "flip-encoded-bits",
      probability: 0,
      seed: 58,
    },
    { type: "decode" },
    { type: "invert" },
  ]);

  assert.equal(result.type, "decoded");
  assert.deepEqual(result.data, pixels);
});

test("executes effects in pipeline order", () => {
  const { corrupt, bytes } = context;

  const combined = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "shift-rb", offset: 1 },
    {
      type: "flip-bits",
      probability: 0.5,
      seed: 58,
    },
  ]);

  const intermediate = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "shift-rb", offset: 1 },
    { type: "encode", format: "png" },
  ]);

  const sequential = corrupt.runPipeline(intermediate.data, [
    { type: "decode" },
    {
      type: "flip-bits",
      probability: 0.5,
      seed: 58,
    },
  ]);

  assert.deepEqual(combined, sequential);
});

// Seed reproducibility

test("identical seeds produce identical results", () => {
  const { corrupt } = context;

  const input = new Uint8Array(1024);

  const pipeline = [{
    type: "flip-encoded-bits",
    probability: 0.5,
    seed: 58,
  }];

  const first = corrupt.runPipeline(input, pipeline);
  const second = corrupt.runPipeline(input, pipeline);

  assert.deepEqual(first, second);
});

test("different seeds produce different results", () => {
  const { corrupt } = context;

  const input = new Uint8Array(1024);

  const first = corrupt.runPipeline(input, [
    {
      type: "flip-encoded-bits",
      probability: 0.5,
      seed: 58,
    },
  ]);

  const second = corrupt.runPipeline(input, [
    {
      type: "flip-encoded-bits",
      probability: 0.5,
      seed: 123,
    },
  ]);

  assert.notDeepEqual(first.data, second.data);
});

// Invalid pipelines

test("rejects encoding an already encoded image", () => {
  const { corrupt, bytes } = context;

  assert.throws(() =>
    corrupt.runPipeline(bytes, [
      { type: "encode", format: "png" },
    ]),
  );
});

test("rejects decoding an already decoded image", () => {
  const { corrupt, bytes } = context;

  assert.throws(() =>
    corrupt.runPipeline(bytes, [
      { type: "decode" },
      { type: "decode" },
    ]),
  );
});

test("rejects raw encoded effects on decoded images", () => {
  const { corrupt, bytes } = context;

  assert.throws(() =>
    corrupt.runPipeline(bytes, [
      { type: "decode" },
      { type: "replace-bytes" },
    ]),
  );
});

test("rejects invalid byte ranges", () => {
  const { corrupt } = context;

  assert.throws(() =>
    corrupt.runPipeline(new Uint8Array(16), [
      {
        type: "flip-encoded-bits",
        range: { begin: 0, end: 17 },
      },
    ]),
  );
});

test("rejects invalid JPEG quality", () => {
  const { corrupt, bytes } = context;

  assert.throws(() =>
    corrupt.runPipeline(bytes, [
      { type: "decode" },
      { type: "encode", format: "jpeg", quality: 101 },
    ]),
  );
});

test("rejects undecodable input", () => {
  const { corrupt } = context;

  assert.throws(() =>
    corrupt.runPipeline(
      new Uint8Array([1, 2, 3, 4]),
      [{ type: "decode" }],
    ),
  );
});

test("remains usable after a failed pipeline", () => {
  const { corrupt, bytes, pixels } = context;

  assert.throws(() =>
    corrupt.runPipeline(bytes, [
      { type: "invert" },
    ]),
  );

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
  ]);

  assert.equal(result.type, "decoded");
  assert.deepEqual(result.data, pixels);
});
