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

// Dithering package integration

test("exports public dithering defaults", () => {
  assert.deepEqual(EFFECT_DEFAULTS.dither, {
    algorithm: "ordered",
    levels: 2,
    monochrome: true,
    matrixSize: 4,
  });
});

test("exports dithering normalization", () => {
  assert.deepEqual(normalizeStep({ type: "dither" }), {
    type: "dither",
    algorithm: "ordered",
    levels: 2,
    monochrome: true,
    matrixSize: 4,
  });

  assert.deepEqual(
    normalizePipeline([
      { type: "decode" },
      {
        type: "dither",
        algorithm: "atkinson",
        monochrome: false,
      },
    ]),
    [
      { type: "decode" },
      {
        type: "dither",
        algorithm: "atkinson",
        levels: 2,
        monochrome: false,
        matrixSize: 4,
      },
    ],
  );
});

test("exposes direct dithering bindings from the installed package", async () => {
  const corrupt = await createCorrupt();
  const { wasm } = corrupt;

  assert.equal(typeof wasm.dither, "function");

  const { Ordered, FloydSteinberg, Atkinson } = wasm.DitherAlgorithm;

  assert.equal(typeof Ordered.value, "number");
  assert.equal(typeof FloydSteinberg.value, "number");
  assert.equal(typeof Atkinson.value, "number");

  assert.equal(
    new Set([Ordered.value, FloydSteinberg.value, Atkinson.value]).size,
    3,
  );

  const image = wasm.Image.create(
    2,
    1,
    new Uint8Array([100, 100, 100, 58, 100, 100, 100, 123]),
  );

  try {
    wasm.dither(image, FloydSteinberg, 2, true, 4);

    assert.deepEqual(
      image.data(),
      new Uint8Array([0, 0, 0, 58, 255, 255, 255, 123]),
    );
  } finally {
    image.delete();
  }
});

for (const [algorithm, enumName] of [
  ["ordered", "Ordered"],
  ["floyd-steinberg", "FloydSteinberg"],
  ["atkinson", "Atkinson"],
]) {
  test(`executes ${algorithm} dithering from the installed package`, async () => {
    const corrupt = await createCorrupt();
    const { wasm } = corrupt;

    const pixels = new Uint8Array([
      128, 128, 128, 255, 128, 128, 128, 128, 128, 128, 128, 58, 128, 128, 128,
      0,
    ]);

    const image = wasm.Image.create(2, 2, pixels);

    try {
      const encoded = image.encodePng();

      try {
        const bytes = encoded.data();

        const result = corrupt.runPipeline(bytes, [
          { type: "decode" },
          {
            type: "dither",
            algorithm,
            levels: 2,
            monochrome: true,
            matrixSize: 2,
          },
        ]);

        assert.equal(result.type, "decoded");
        assert.equal(result.width, 2);
        assert.equal(result.height, 2);

        wasm.dither(image, wasm.DitherAlgorithm[enumName], 2, true, 2);

        assert.deepEqual(result.data, image.data());

        for (let i = 0; i < result.data.length; i += 4) {
          assert.ok([0, 255].includes(result.data[i]));
          assert.equal(result.data[i], result.data[i + 1]);
          assert.equal(result.data[i], result.data[i + 2]);
          assert.equal(result.data[i + 3], pixels[i + 3]);
        }
      } finally {
        encoded.delete();
      }
    } finally {
      image.delete();
    }
  });
}

test("supports dithered PNG round trips from the installed package", async () => {
  const corrupt = await createCorrupt();

  const image = corrupt.wasm.Image.create(
    2,
    2,
    new Uint8Array([
      255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 58, 128, 128, 128, 0,
    ]),
  );

  try {
    const encoded = image.encodePng();

    try {
      const bytes = encoded.data();

      const pipeline = [
        { type: "decode" },
        {
          type: "dither",
          algorithm: "atkinson",
          levels: 4,
          monochrome: false,
        },
      ];

      const expected = corrupt.runPipeline(bytes, pipeline);

      const result = corrupt.runPipeline(bytes, [
        ...pipeline,
        { type: "encode", format: "png" },
      ]);

      assert.equal(result.type, "encoded");

      assert.deepEqual(
        result.data.slice(0, 8),
        new Uint8Array([137, 80, 78, 71, 13, 10, 26, 10]),
      );

      const decoded = corrupt.runPipeline(result.data, [{ type: "decode" }]);

      assert.deepEqual(decoded, expected);
    } finally {
      encoded.delete();
    }
  } finally {
    image.delete();
  }
});

test("rejects invalid dithering configurations from the installed package", async () => {
  const corrupt = await createCorrupt();

  const image = corrupt.wasm.Image.create(
    1,
    1,
    new Uint8Array([128, 128, 128, 255]),
  );

  try {
    const encoded = image.encodePng();

    try {
      const bytes = encoded.data();

      for (const step of [
        { type: "dither", algorithm: "unknown" },
        { type: "dither", levels: 0 },
        { type: "dither", levels: 2.5 },
        { type: "dither", matrixSize: 3 },
        { type: "dither", monochrome: "false" },
      ]) {
        assert.throws(() =>
          corrupt.runPipeline(bytes, [{ type: "decode" }, step]),
        );
      }

      const result = corrupt.runPipeline(bytes, [
        { type: "decode" },
        { type: "dither" },
      ]);

      assert.equal(result.type, "decoded");
    } finally {
      encoded.delete();
    }
  } finally {
    image.delete();
  }
});
