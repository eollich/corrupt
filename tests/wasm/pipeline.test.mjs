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

  const result = corrupt.runPipeline(bytes, [{ type: "decode" }]);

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
      0, 255, 255, 255, 255, 0, 255, 128, 255, 255, 0, 64, 127, 127, 127, 255,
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

  assert.throws(() => corrupt.runPipeline(bytes, [{ type: "invert" }]));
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
      0, 0, 0, 255, 0, 255, 0, 128, 128, 0, 255, 64, 128, 128, 255, 255,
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
      0, 255, 0, 128, 255, 0, 0, 255, 128, 128, 128, 255, 0, 0, 255, 64,
    ]),
  );
});

// Raw encoded effects

test("flips encoded bits within a byte range", () => {
  const { corrupt } = context;

  const result = corrupt.runPipeline(new Uint8Array([0, 1, 2, 3, 4, 5]), [
    {
      type: "flip-encoded-bits",
      probability: 1,
      seed: 58,
      range: { begin: 2, end: 4 },
    },
  ]);

  assert.equal(result.type, "encoded");

  assert.deepEqual(result.data, new Uint8Array([0, 1, 253, 252, 4, 5]));
});

test("omitted byte range covers the entire buffer", () => {
  const { corrupt } = context;

  const result = corrupt.runPipeline(new Uint8Array([0, 1, 2, 255]), [
    {
      type: "flip-encoded-bits",
      probability: 1,
      seed: 58,
    },
  ]);

  assert.deepEqual(result.data, new Uint8Array([255, 254, 253, 0]));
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

  assert.deepEqual(result.data.slice(0, 64), input.slice(0, 64));

  assert.deepEqual(result.data.slice(192), input.slice(192));

  assert.notDeepEqual(result.data.slice(64, 192), input.slice(64, 192));
});

test("swaps blocks without changing buffer length", () => {
  const { corrupt } = context;

  const input = Uint8Array.from({ length: 256 }, (_, i) => i);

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

  assert.deepEqual(result.data.slice().sort(), input.slice().sort());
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

  assert.deepEqual(result.data.slice(0, 2), new Uint8Array([0xff, 0xd8]));

  assert.deepEqual(result.data.slice(-2), new Uint8Array([0xff, 0xd9]));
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
      0xff, 0xd8, 0xff, 0xda, 0x00, 0x02, 0x12, 0x34, 0xff, 0x00, 0x56, 0x78,
      0xff, 0xd0, 0x9a, 0xbc, 0xff, 0xd9,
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

    const protectedIndices = [0, 1, 2, 3, 4, 5, 8, 9, 12, 13, 16, 17];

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

  const pipeline = [
    {
      type: "flip-encoded-bits",
      probability: 0.5,
      seed: 58,
    },
  ];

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
    corrupt.runPipeline(bytes, [{ type: "encode", format: "png" }]),
  );
});

test("rejects decoding an already decoded image", () => {
  const { corrupt, bytes } = context;

  assert.throws(() =>
    corrupt.runPipeline(bytes, [{ type: "decode" }, { type: "decode" }]),
  );
});

test("rejects raw encoded effects on decoded images", () => {
  const { corrupt, bytes } = context;

  assert.throws(() =>
    corrupt.runPipeline(bytes, [{ type: "decode" }, { type: "replace-bytes" }]),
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
    corrupt.runPipeline(new Uint8Array([1, 2, 3, 4]), [{ type: "decode" }]),
  );
});

test("remains usable after a failed pipeline", () => {
  const { corrupt, bytes, pixels } = context;

  assert.throws(() => corrupt.runPipeline(bytes, [{ type: "invert" }]));

  const result = corrupt.runPipeline(bytes, [{ type: "decode" }]);

  assert.equal(result.type, "decoded");
  assert.deepEqual(result.data, pixels);
});

// Dithering pipeline integration

test("applies default dithering parameters", () => {
  const { corrupt, bytes } = context;

  const implicit = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "dither" },
  ]);

  const explicit = corrupt.runPipeline(bytes, [
    { type: "decode" },
    {
      type: "dither",
      algorithm: "ordered",
      levels: 2,
      monochrome: true,
      matrixSize: 4,
    },
  ]);

  assert.equal(implicit.type, "decoded");
  assert.deepEqual(implicit, explicit);
});

for (const [algorithm, enumName] of [
  ["ordered", "Ordered"],
  ["floyd-steinberg", "FloydSteinberg"],
  ["atkinson", "Atkinson"],
]) {
  test(`supports ${algorithm} dithering in a pipeline`, () => {
    const { corrupt, bytes, pixels, width, height } = context;

    const result = corrupt.runPipeline(bytes, [
      { type: "decode" },
      {
        type: "dither",
        algorithm,
      },
    ]);

    assert.equal(result.type, "decoded");
    assert.equal(result.width, width);
    assert.equal(result.height, height);
    assert.equal(result.data.length, pixels.length);
    assert.notDeepEqual(result.data, pixels);

    for (let i = 0; i < result.data.length; i += 4) {
      assert.ok([0, 255].includes(result.data[i]));
      assert.equal(result.data[i], result.data[i + 1]);
      assert.equal(result.data[i], result.data[i + 2]);
      assert.equal(result.data[i + 3], pixels[i + 3]);
    }
  });

  for (const monochrome of [true, false]) {
    test(`${algorithm} pipeline matches direct binding with monochrome=${monochrome}`, () => {
      const { corrupt, bytes, pixels, width, height } = context;
      const { wasm } = corrupt;

      const image = wasm.Image.create(width, height, pixels);

      try {
        wasm.dither(image, wasm.DitherAlgorithm[enumName], 4, monochrome, 8);

        const result = corrupt.runPipeline(bytes, [
          { type: "decode" },
          {
            type: "dither",
            algorithm,
            levels: 4,
            monochrome,
            matrixSize: 8,
          },
        ]);

        assert.equal(result.type, "decoded");
        assert.equal(result.width, width);
        assert.equal(result.height, height);
        assert.deepEqual(result.data, image.data());
      } finally {
        image.delete();
      }
    });
  }

  test(`${algorithm} pipeline preserves RGB pixels at 256 levels`, () => {
    const { corrupt, bytes, pixels } = context;

    const result = corrupt.runPipeline(bytes, [
      { type: "decode" },
      {
        type: "dither",
        algorithm,
        levels: 256,
        monochrome: false,
      },
    ]);

    assert.equal(result.type, "decoded");
    assert.deepEqual(result.data, pixels);
  });

  test(`${algorithm} pipeline produces deterministic results`, () => {
    const { corrupt, bytes } = context;

    const pipeline = [
      { type: "decode" },
      {
        type: "dither",
        algorithm,
        levels: 4,
        monochrome: false,
      },
    ];

    const first = corrupt.runPipeline(bytes, pipeline);
    const second = corrupt.runPipeline(bytes, pipeline);

    assert.deepEqual(first, second);
  });
}

// Parameter forwarding

test("forwards the ordered dithering matrix size through the pipeline", () => {
  const { corrupt } = context;
  const { wasm } = corrupt;

  const image = wasm.Image.create(
    2,
    2,
    new Uint8Array([
      48, 48, 48, 255, 48, 48, 48, 128, 48, 48, 48, 58, 48, 48, 48, 0,
    ]),
  );

  try {
    const encoded = image.encodePng();

    try {
      const bytes = encoded.data();

      const first = corrupt.runPipeline(bytes, [
        { type: "decode" },
        {
          type: "dither",
          matrixSize: 2,
        },
      ]);

      const second = corrupt.runPipeline(bytes, [
        { type: "decode" },
        {
          type: "dither",
          matrixSize: 4,
        },
      ]);

      assert.equal(first.type, "decoded");
      assert.equal(second.type, "decoded");

      assert.deepEqual(
        first.data,
        new Uint8Array([
          0, 0, 0, 255, 0, 0, 0, 128, 255, 255, 255, 58, 0, 0, 0, 0,
        ]),
      );

      assert.deepEqual(
        second.data,
        new Uint8Array([0, 0, 0, 255, 0, 0, 0, 128, 0, 0, 0, 58, 0, 0, 0, 0]),
      );
    } finally {
      encoded.delete();
    }
  } finally {
    image.delete();
  }
});

test("preserves false monochrome configuration through the pipeline", () => {
  const { corrupt, bytes } = context;

  const monochrome = corrupt.runPipeline(bytes, [
    { type: "decode" },
    {
      type: "dither",
      monochrome: true,
    },
  ]);

  const rgb = corrupt.runPipeline(bytes, [
    { type: "decode" },
    {
      type: "dither",
      monochrome: false,
    },
  ]);

  assert.equal(monochrome.type, "decoded");
  assert.equal(rgb.type, "decoded");

  assert.notDeepEqual(monochrome.data, rgb.data);

  // The first source pixel is pure red.
  assert.deepEqual(rgb.data.slice(0, 4), new Uint8Array([255, 0, 0, 255]));
});

for (const algorithm of ["floyd-steinberg", "atkinson"]) {
  test(`${algorithm} pipeline ignores the matrix size`, () => {
    const { corrupt, bytes } = context;

    const first = corrupt.runPipeline(bytes, [
      { type: "decode" },
      {
        type: "dither",
        algorithm,
        matrixSize: 4,
      },
    ]);

    const second = corrupt.runPipeline(bytes, [
      { type: "decode" },
      {
        type: "dither",
        algorithm,
        matrixSize: 0,
      },
    ]);

    assert.deepEqual(first, second);
  });
}

// Encoding and representation transitions

test("encodes a dithered image as PNG", () => {
  const { corrupt, bytes } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "dither" },
    { type: "encode", format: "png" },
  ]);

  assert.equal(result.type, "encoded");

  assert.deepEqual(
    result.data.slice(0, 8),
    new Uint8Array([137, 80, 78, 71, 13, 10, 26, 10]),
  );
});

for (const algorithm of ["ordered", "floyd-steinberg", "atkinson"]) {
  test(`${algorithm} supports lossless PNG round trips`, () => {
    const { corrupt, bytes } = context;

    const effect = {
      type: "dither",
      algorithm,
      levels: 4,
      monochrome: false,
    };

    const expected = corrupt.runPipeline(bytes, [{ type: "decode" }, effect]);

    const result = corrupt.runPipeline(bytes, [
      { type: "decode" },
      effect,
      { type: "encode", format: "png" },
      { type: "decode" },
    ]);

    assert.equal(result.type, "decoded");
    assert.deepEqual(result, expected);
  });
}

test("encodes a dithered image as JPEG", () => {
  const { corrupt, bytes } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    {
      type: "dither",
      algorithm: "floyd-steinberg",
    },
    { type: "encode", format: "jpeg", quality: 90 },
  ]);

  assert.equal(result.type, "encoded");

  assert.deepEqual(result.data.slice(0, 2), new Uint8Array([0xff, 0xd8]));

  assert.deepEqual(result.data.slice(-2), new Uint8Array([0xff, 0xd9]));
});

test("supports JPEG round trips after dithering", () => {
  const { corrupt, bytes, width, height } = context;

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    {
      type: "dither",
      algorithm: "atkinson",
    },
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

// Effect composition

test("composes dithering with other decoded effects", () => {
  const { corrupt, bytes, pixels, width, height } = context;
  const { wasm } = corrupt;

  const image = wasm.Image.create(width, height, pixels);

  try {
    wasm.invert(image);

    wasm.dither(image, wasm.DitherAlgorithm.FloydSteinberg, 4, false, 4);

    wasm.shiftRBChannels(image, 1);

    const result = corrupt.runPipeline(bytes, [
      { type: "decode" },
      { type: "invert" },
      {
        type: "dither",
        algorithm: "floyd-steinberg",
        levels: 4,
        monochrome: false,
      },
      { type: "shift-rb", offset: 1 },
    ]);

    assert.equal(result.type, "decoded");
    assert.deepEqual(result.data, image.data());
  } finally {
    image.delete();
  }
});

test("executes dithering and inversion in pipeline order", () => {
  const { corrupt, bytes } = context;

  const first = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "dither" },
    { type: "invert" },
  ]);

  const second = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "invert" },
    { type: "dither" },
  ]);

  assert.equal(first.type, "decoded");
  assert.equal(second.type, "decoded");
  assert.notDeepEqual(first.data, second.data);
});

test("supports multiple dithering effects in one pipeline", () => {
  const { corrupt, bytes, pixels, width, height } = context;
  const { wasm } = corrupt;

  const image = wasm.Image.create(width, height, pixels);

  try {
    wasm.dither(image, wasm.DitherAlgorithm.Ordered, 4, false, 2);

    wasm.dither(image, wasm.DitherAlgorithm.Atkinson, 2, true, 4);

    const result = corrupt.runPipeline(bytes, [
      { type: "decode" },
      {
        type: "dither",
        algorithm: "ordered",
        levels: 4,
        monochrome: false,
        matrixSize: 2,
      },
      {
        type: "dither",
        algorithm: "atkinson",
        levels: 2,
        monochrome: true,
      },
    ]);

    assert.equal(result.type, "decoded");
    assert.deepEqual(result.data, image.data());
  } finally {
    image.delete();
  }
});

test("composes dithering with raw encoded effects", () => {
  const { corrupt, bytes } = context;

  const expected = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "dither" },
  ]);

  const result = corrupt.runPipeline(bytes, [
    { type: "decode" },
    { type: "dither" },
    { type: "encode", format: "png" },
    {
      type: "flip-encoded-bits",
      probability: 0,
      seed: 58,
    },
    { type: "decode" },
  ]);

  assert.deepEqual(result, expected);
});

for (const type of ["flip-jpeg-bits", "replace-jpeg-bytes"]) {
  test(`composes dithering with ${type}`, () => {
    const { corrupt, bytes } = context;

    const expected = corrupt.runPipeline(bytes, [
      { type: "decode" },
      { type: "dither" },
      { type: "encode", format: "jpeg" },
    ]);

    const result = corrupt.runPipeline(bytes, [
      { type: "decode" },
      { type: "dither" },
      { type: "encode", format: "jpeg" },
      {
        type,
        probability: 0,
        seed: 58,
      },
    ]);

    assert.equal(result.type, "encoded");
    assert.deepEqual(result, expected);
  });
}

// Low-level pipeline interface

test("executes dithering without the TypeScript wrapper", () => {
  const { corrupt, bytes } = context;

  const pipeline = [
    { type: "decode" },
    {
      type: "dither",
      algorithm: "atkinson",
      levels: 4,
      monochrome: false,
      matrixSize: 8,
    },
  ];

  const direct = corrupt.wasm.runPipeline(bytes, pipeline);
  const wrapped = corrupt.runPipeline(bytes, pipeline);

  assert.equal(direct.type, "decoded");
  assert.deepEqual(direct, wrapped);
});

for (const parameter of ["algorithm", "levels", "monochrome", "matrixSize"]) {
  test(`low-level dithering rejects missing ${parameter}`, () => {
    const { corrupt, bytes } = context;

    const step = {
      type: "dither",
      algorithm: "ordered",
      levels: 2,
      monochrome: true,
      matrixSize: 4,
    };

    delete step[parameter];

    assert.throws(() =>
      corrupt.wasm.runPipeline(bytes, [{ type: "decode" }, step]),
    );
  });
}

// Representation validation

test("rejects dithering an encoded image", () => {
  const { corrupt, bytes } = context;

  assert.throws(() => corrupt.runPipeline(bytes, [{ type: "dither" }]));
});

test("rejects dithering after encoding without decoding again", () => {
  const { corrupt, bytes } = context;

  assert.throws(() =>
    corrupt.runPipeline(bytes, [
      { type: "decode" },
      { type: "encode", format: "png" },
      { type: "dither" },
    ]),
  );
});

// Dithering parameter validation

test("rejects unknown dithering algorithm strings", () => {
  const { corrupt, bytes } = context;

  for (const algorithm of [
    "unknown",
    "Ordered",
    "FloydSteinberg",
    "floyd_steinberg",
    "bayer",
    "",
  ]) {
    assert.throws(() =>
      corrupt.runPipeline(bytes, [
        { type: "decode" },
        {
          type: "dither",
          algorithm,
        },
      ]),
    );
  }
});

test("rejects non-string dithering algorithms", () => {
  const { corrupt, bytes } = context;

  for (const algorithm of [0, 1, true, {}, []]) {
    assert.throws(() =>
      corrupt.runPipeline(bytes, [
        { type: "decode" },
        {
          type: "dither",
          algorithm,
        },
      ]),
    );
  }
});

for (const algorithm of ["ordered", "floyd-steinberg", "atkinson"]) {
  test(`${algorithm} pipeline rejects out-of-range levels`, () => {
    const { corrupt, bytes } = context;

    for (const levels of [-1, 0, 1, 257]) {
      assert.throws(() =>
        corrupt.runPipeline(bytes, [
          { type: "decode" },
          {
            type: "dither",
            algorithm,
            levels,
          },
        ]),
      );
    }
  });
}

test("rejects invalid dithering level types", () => {
  const { corrupt, bytes } = context;

  for (const levels of [2.5, NaN, Infinity, -Infinity, "4", true, {}, []]) {
    assert.throws(() =>
      corrupt.runPipeline(bytes, [
        { type: "decode" },
        {
          type: "dither",
          levels,
        },
      ]),
    );
  }
});

test("rejects unsupported ordered dithering matrix sizes", () => {
  const { corrupt, bytes } = context;

  for (const matrixSize of [-1, 0, 1, 3, 5, 16]) {
    assert.throws(() =>
      corrupt.runPipeline(bytes, [
        { type: "decode" },
        {
          type: "dither",
          matrixSize,
        },
      ]),
    );
  }
});

test("rejects invalid dithering matrix size types", () => {
  const { corrupt, bytes } = context;

  for (const matrixSize of [4.5, NaN, Infinity, -Infinity, "4", true, {}, []]) {
    assert.throws(() =>
      corrupt.runPipeline(bytes, [
        { type: "decode" },
        {
          type: "dither",
          matrixSize,
        },
      ]),
    );
  }
});

test("rejects non-boolean monochrome parameters", () => {
  const { corrupt, bytes } = context;

  for (const monochrome of [0, 1, "true", "false", {}, []]) {
    assert.throws(() =>
      corrupt.runPipeline(bytes, [
        { type: "decode" },
        {
          type: "dither",
          monochrome,
        },
      ]),
    );
  }
});

// Error recovery

test("remains usable after dithering parser failure", () => {
  const { corrupt, bytes } = context;

  const pipeline = [{ type: "decode" }, { type: "dither" }];

  const expected = corrupt.runPipeline(bytes, pipeline);

  assert.throws(() =>
    corrupt.runPipeline(bytes, [
      { type: "decode" },
      {
        type: "dither",
        algorithm: "unknown",
      },
    ]),
  );

  const result = corrupt.runPipeline(bytes, pipeline);

  assert.deepEqual(result, expected);
});

test("remains usable after dithering engine failure", () => {
  const { corrupt, bytes } = context;

  const pipeline = [{ type: "decode" }, { type: "dither" }];

  const expected = corrupt.runPipeline(bytes, pipeline);

  assert.throws(() =>
    corrupt.runPipeline(bytes, [
      { type: "decode" },
      { type: "invert" },
      {
        type: "dither",
        levels: 0,
      },
    ]),
  );

  const result = corrupt.runPipeline(bytes, pipeline);

  assert.deepEqual(result, expected);
});
test("diagnose dithering pipeline integration", () => {
  const { corrupt, bytes, pixels, width, height } = context;
  const { wasm } = corrupt;

  const image = wasm.Image.create(width, height, pixels);

  try {
    console.log("1. Testing direct binding");

    wasm.dither(
      image,
      wasm.DitherAlgorithm.Ordered,
      2,
      true,
      4,
    );

    console.log("2. Direct binding succeeded");

    const pipeline = [
      { type: "decode" },
      {
        type: "dither",
        algorithm: "ordered",
        levels: 2,
        monochrome: true,
        matrixSize: 4,
      },
    ];

    console.log("3. Testing low-level pipeline");

    const direct = wasm.runPipeline(bytes, pipeline);

    console.log("4. Low-level pipeline succeeded");

    const wrapped = corrupt.runPipeline(bytes, pipeline);

    console.log("5. High-level pipeline succeeded");

    assert.deepEqual(direct.data, image.data());
    assert.deepEqual(wrapped, direct);
  } finally {
    image.delete();
  }
});
