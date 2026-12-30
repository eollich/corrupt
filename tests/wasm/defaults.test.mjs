import assert from "node:assert/strict";
import { test } from "node:test";

import {
  DEFAULT_SEED,
  EFFECT_DEFAULTS,
  ENCODING_DEFAULTS,
  normalizeStep,
  normalizePipeline,
} from "../../typescript/defaults.js";

// Default constants

test("exports the default seed", () => {
  assert.equal(DEFAULT_SEED, 58);
});

test("exports the expected effect defaults", () => {
  assert.deepEqual(EFFECT_DEFAULTS, {
    "flip-bits": {
      probability: 0.02,
      seed: 58,
    },
    "shift-rb": {
      offset: 20,
    },
    scanlines: {
      probability: 0.25,
      maxOffset: 100,
      thickness: 10,
      seed: 58,
      direction: "horizontal",
    },
    "pixel-sort": {
      minLuma: 0,
      maxLuma: 255,
      ascending: true,
      direction: "horizontal",
    },
    dither: {
      algorithm: "ordered",
      levels: 2,
      monochrome: true,
      matrixSize: 4,
    },
    "flip-encoded-bits": {
      probability: 0.0001,
      seed: 58,
    },
    "replace-bytes": {
      probability: 0.001,
      seed: 58,
    },
    "swap-blocks": {
      blockSize: 16,
      count: 1,
      seed: 58,
    },
    "duplicate-blocks": {
      blockSize: 16,
      count: 1,
      seed: 58,
    },
    "delete-blocks": {
      blockSize: 16,
      count: 1,
      seed: 58,
    },
    "flip-jpeg-bits": {
      probability: 0.0001,
      seed: 58,
    },
    "replace-jpeg-bytes": {
      probability: 0.001,
      seed: 58,
    },
  });
});

test("exports the expected encoding defaults", () => {
  assert.deepEqual(ENCODING_DEFAULTS, {
    jpeg: {
      quality: 90,
    },
  });
});

// Effects without parameters

for (const type of ["decode", "invert"]) {
  test(`normalizes ${type} without adding parameters`, () => {
    const step = { type };
    const result = normalizeStep(step);

    assert.deepEqual(result, step);
    assert.notEqual(result, step);
  });
}

// Default effect normalization

for (const [type, defaults] of Object.entries(EFFECT_DEFAULTS)) {
  test(`applies defaults to ${type}`, () => {
    const result = normalizeStep({ type });

    assert.deepEqual(result, {
      type,
      ...defaults,
    });
  });
}

// Explicit parameters

test("preserves explicitly provided flip-bit parameters", () => {
  const step = {
    type: "flip-bits",
    probability: 0.5,
    seed: 123,
  };

  assert.deepEqual(normalizeStep(step), step);
});

test("preserves explicitly provided scanline parameters", () => {
  const step = {
    type: "scanlines",
    probability: 0.75,
    maxOffset: 50,
    thickness: 5,
    seed: 123,
    direction: "vertical",
  };

  assert.deepEqual(normalizeStep(step), step);
});

test("preserves explicitly provided pixel-sort parameters", () => {
  const step = {
    type: "pixel-sort",
    minLuma: 50,
    maxLuma: 200,
    ascending: false,
    direction: "both",
  };

  assert.deepEqual(normalizeStep(step), step);
});

for (const type of ["swap-blocks", "duplicate-blocks", "delete-blocks"]) {
  test(`preserves explicitly provided ${type} parameters`, () => {
    const step = {
      type,
      blockSize: 32,
      count: 3,
      seed: 123,
      range: { begin: 10, end: 100 },
    };

    assert.deepEqual(normalizeStep(step), step);
  });
}

// Partial parameters

test("fills only missing flip-bit parameters", () => {
  assert.deepEqual(
    normalizeStep({
      type: "flip-bits",
      probability: 0.5,
    }),
    {
      type: "flip-bits",
      probability: 0.5,
      seed: 58,
    },
  );
});

test("fills only missing scanline parameters", () => {
  assert.deepEqual(
    normalizeStep({
      type: "scanlines",
      thickness: 3,
      direction: "both",
    }),
    {
      type: "scanlines",
      probability: 0.25,
      maxOffset: 100,
      thickness: 3,
      seed: 58,
      direction: "both",
    },
  );
});

// Falsy values

test("preserves zero probability and zero seed", () => {
  assert.deepEqual(
    normalizeStep({
      type: "flip-bits",
      probability: 0,
      seed: 0,
    }),
    {
      type: "flip-bits",
      probability: 0,
      seed: 0,
    },
  );
});

test("preserves zero channel offset", () => {
  assert.deepEqual(
    normalizeStep({
      type: "shift-rb",
      offset: 0,
    }),
    {
      type: "shift-rb",
      offset: 0,
    },
  );
});

test("preserves zero scanline displacement", () => {
  const result = normalizeStep({
    type: "scanlines",
    maxOffset: 0,
  });

  assert.equal(result.maxOffset, 0);
});

test("preserves false sorting direction", () => {
  const result = normalizeStep({
    type: "pixel-sort",
    ascending: false,
  });

  assert.equal(result.ascending, false);
});

test("preserves zero block count", () => {
  const result = normalizeStep({
    type: "swap-blocks",
    count: 0,
  });

  assert.equal(result.count, 0);
});

// Undefined parameters

test("applies defaults to explicitly undefined parameters", () => {
  assert.deepEqual(
    normalizeStep({
      type: "flip-bits",
      probability: undefined,
      seed: undefined,
    }),
    {
      type: "flip-bits",
      probability: 0.02,
      seed: 58,
    },
  );
});

// Optional byte ranges

for (const type of [
  "flip-encoded-bits",
  "replace-bytes",
  "swap-blocks",
  "duplicate-blocks",
  "delete-blocks",
]) {
  test(`preserves the byte range for ${type}`, () => {
    const range = { begin: 10, end: 100 };

    const result = normalizeStep({
      type,
      range,
    });

    assert.deepEqual(result.range, range);
  });

  test(`does not introduce a byte range for ${type}`, () => {
    const result = normalizeStep({ type });

    assert.equal(Object.hasOwn(result, "range"), false);
  });
}

// Encoding normalization

test("normalizes PNG encoding without adding quality", () => {
  assert.deepEqual(
    normalizeStep({
      type: "encode",
      format: "png",
    }),
    {
      type: "encode",
      format: "png",
    },
  );
});

test("applies the default JPEG quality", () => {
  assert.deepEqual(
    normalizeStep({
      type: "encode",
      format: "jpeg",
    }),
    {
      type: "encode",
      format: "jpeg",
      quality: 90,
    },
  );
});

test("preserves explicitly provided JPEG quality", () => {
  assert.deepEqual(
    normalizeStep({
      type: "encode",
      format: "jpeg",
      quality: 75,
    }),
    {
      type: "encode",
      format: "jpeg",
      quality: 75,
    },
  );
});

// Complete pipeline normalization

test("normalizes an empty pipeline", () => {
  const pipeline = [];
  const result = normalizePipeline(pipeline);

  assert.deepEqual(result, []);
  assert.notEqual(result, pipeline);
});

test("normalizes a complete pipeline in order", () => {
  const pipeline = [
    { type: "decode" },
    { type: "shift-rb" },
    { type: "flip-bits", seed: 123 },
    { type: "encode", format: "jpeg" },
  ];

  assert.deepEqual(normalizePipeline(pipeline), [
    {
      type: "decode",
    },
    {
      type: "shift-rb",
      offset: 20,
    },
    {
      type: "flip-bits",
      probability: 0.02,
      seed: 123,
    },
    {
      type: "encode",
      format: "jpeg",
      quality: 90,
    },
  ]);
});

// Immutability

test("does not mutate the original step", () => {
  const step = Object.freeze({
    type: "flip-bits",
  });

  const result = normalizeStep(step);

  assert.deepEqual(step, {
    type: "flip-bits",
  });

  assert.notEqual(result, step);
});

test("does not mutate the original pipeline", () => {
  const pipeline = Object.freeze([
    Object.freeze({ type: "decode" }),
    Object.freeze({ type: "flip-bits" }),
  ]);

  const result = normalizePipeline(pipeline);

  assert.deepEqual(pipeline, [{ type: "decode" }, { type: "flip-bits" }]);

  assert.notEqual(result, pipeline);

  for (let i = 0; i < pipeline.length; ++i) {
    assert.notEqual(result[i], pipeline[i]);
  }
});

test("modifying a normalized parameter does not modify defaults", () => {
  const result = normalizeStep({
    type: "flip-bits",
  });

  result.probability = 0.75;
  result.seed = 123;

  assert.equal(EFFECT_DEFAULTS["flip-bits"].probability, 0.02);
  assert.equal(EFFECT_DEFAULTS["flip-bits"].seed, 58);
});

// Validation boundaries

test("leaves probability validation to the engine", () => {
  const result = normalizeStep({
    type: "flip-bits",
    probability: 1.5,
  });

  assert.equal(result.probability, 1.5);
});

test("leaves JPEG quality validation to the engine", () => {
  const result = normalizeStep({
    type: "encode",
    format: "jpeg",
    quality: 101,
  });

  assert.equal(result.quality, 101);
});

test("rejects unknown pipeline step types", () => {
  assert.throws(
    () => normalizeStep({ type: "unknown-effect" }),
    /Unknown pipeline step/,
  );
});
// Dithering normalization

test("preserves explicitly provided dithering parameters", () => {
  const step = {
    type: "dither",
    algorithm: "floyd-steinberg",
    levels: 4,
    monochrome: false,
    matrixSize: 8,
  };

  assert.deepEqual(normalizeStep(step), step);
});

test("preserves all supported dithering algorithms", () => {
  for (const algorithm of ["ordered", "floyd-steinberg", "atkinson"]) {
    const result = normalizeStep({
      type: "dither",
      algorithm,
    });

    assert.equal(result.algorithm, algorithm);
  }
});

test("fills only missing dithering parameters", () => {
  assert.deepEqual(
    normalizeStep({
      type: "dither",
      algorithm: "atkinson",
      levels: 4,
    }),
    {
      type: "dither",
      algorithm: "atkinson",
      levels: 4,
      monochrome: true,
      matrixSize: 4,
    },
  );
});

test("preserves explicitly provided dithering matrix sizes", () => {
  for (const matrixSize of [2, 4, 8]) {
    const result = normalizeStep({
      type: "dither",
      matrixSize,
    });

    assert.equal(result.matrixSize, matrixSize);
  }
});

test("preserves false monochrome configuration", () => {
  assert.deepEqual(
    normalizeStep({
      type: "dither",
      monochrome: false,
    }),
    {
      type: "dither",
      algorithm: "ordered",
      levels: 2,
      monochrome: false,
      matrixSize: 4,
    },
  );
});

test("preserves zero dithering parameters", () => {
  const result = normalizeStep({
    type: "dither",
    levels: 0,
    matrixSize: 0,
  });

  assert.equal(result.levels, 0);
  assert.equal(result.matrixSize, 0);
});

test("applies defaults to explicitly undefined dithering parameters", () => {
  assert.deepEqual(
    normalizeStep({
      type: "dither",
      algorithm: undefined,
      levels: undefined,
      monochrome: undefined,
      matrixSize: undefined,
    }),
    {
      type: "dither",
      algorithm: "ordered",
      levels: 2,
      monochrome: true,
      matrixSize: 4,
    },
  );
});

test("normalizes a complete pipeline containing dithering", () => {
  const pipeline = [
    { type: "decode" },
    { type: "dither" },
    {
      type: "dither",
      algorithm: "atkinson",
      levels: 4,
      monochrome: false,
    },
    { type: "flip-bits", seed: 123 },
    { type: "encode", format: "png" },
  ];

  assert.deepEqual(normalizePipeline(pipeline), [
    {
      type: "decode",
    },
    {
      type: "dither",
      algorithm: "ordered",
      levels: 2,
      monochrome: true,
      matrixSize: 4,
    },
    {
      type: "dither",
      algorithm: "atkinson",
      levels: 4,
      monochrome: false,
      matrixSize: 4,
    },
    {
      type: "flip-bits",
      probability: 0.02,
      seed: 123,
    },
    {
      type: "encode",
      format: "png",
    },
  ]);
});

test("does not mutate the original dithering step", () => {
  const step = Object.freeze({
    type: "dither",
    algorithm: "atkinson",
    monochrome: false,
  });

  const result = normalizeStep(step);

  assert.deepEqual(step, {
    type: "dither",
    algorithm: "atkinson",
    monochrome: false,
  });

  assert.notEqual(result, step);

  assert.deepEqual(result, {
    type: "dither",
    algorithm: "atkinson",
    levels: 2,
    monochrome: false,
    matrixSize: 4,
  });
});

test("modifying normalized dithering parameters does not modify defaults", () => {
  const result = normalizeStep({
    type: "dither",
  });

  result.algorithm = "atkinson";
  result.levels = 8;
  result.monochrome = false;
  result.matrixSize = 2;

  assert.deepEqual(EFFECT_DEFAULTS.dither, {
    algorithm: "ordered",
    levels: 2,
    monochrome: true,
    matrixSize: 4,
  });
});

test("leaves dithering parameter validation to the engine", () => {
  for (const levels of [-1, 0, 1, 257, 2.5]) {
    const result = normalizeStep({
      type: "dither",
      levels,
    });

    assert.equal(result.levels, levels);
  }

  for (const matrixSize of [-1, 0, 1, 3, 5, 16, 4.5]) {
    const result = normalizeStep({
      type: "dither",
      matrixSize,
    });

    assert.equal(result.matrixSize, matrixSize);
  }
});

test("leaves dithering algorithm validation to the WASM parser", () => {
  for (const algorithm of ["unknown", "Ordered", "floyd_steinberg", ""]) {
    const result = normalizeStep({
      type: "dither",
      algorithm,
    });

    assert.equal(result.algorithm, algorithm);
  }
});
