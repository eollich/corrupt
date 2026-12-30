import assert from "node:assert/strict";
import { test, before } from "node:test";

import { createCorrupt } from "../../typescript/index.js";

import {
  createTestContext,
  createTestPixels,
  TEST_WIDTH,
  TEST_HEIGHT,
} from "./helpers.mjs";

let context;

before(async () => {
  context = await createTestContext();
});

function createImage(pixels = createTestPixels()) {
  return context.corrupt.wasm.Image.create(TEST_WIDTH, TEST_HEIGHT, pixels);
}

// Input buffer ownership

test("Image.create copies the input buffer", () => {
  const pixels = createTestPixels();
  const original = pixels.slice();

  const image = createImage(pixels);

  try {
    pixels.fill(0);

    assert.deepEqual(image.data(), original);
  } finally {
    image.delete();
  }
});

test("EncodedImage.create copies the input buffer", () => {
  const { wasm } = context.corrupt;

  const input = new Uint8Array([1, 2, 3, 4, 5]);
  const original = input.slice();

  const encoded = wasm.EncodedImage.create(input);

  try {
    input.fill(0);

    assert.deepEqual(encoded.data(), original);
  } finally {
    encoded.delete();
  }
});

test("decoded effects do not modify the original input", () => {
  const { wasm } = context.corrupt;

  const pixels = createTestPixels();
  const original = pixels.slice();

  const image = createImage(pixels);

  try {
    wasm.invert(image);

    assert.deepEqual(pixels, original);
    assert.notDeepEqual(image.data(), original);
  } finally {
    image.delete();
  }
});

test("encoded effects do not modify the original input", () => {
  const { wasm } = context.corrupt;

  const input = new Uint8Array([0, 1, 2, 255]);
  const original = input.slice();

  const encoded = wasm.EncodedImage.create(input);

  try {
    wasm.flipEncodedBits(encoded, 1, 58, undefined);

    assert.deepEqual(input, original);
    assert.notDeepEqual(encoded.data(), original);
  } finally {
    encoded.delete();
  }
});

test("copies only the selected Uint8Array subarray", () => {
  const { wasm } = context.corrupt;

  const backing = new Uint8Array([99, 99, 1, 2, 3, 99, 99]);

  const input = backing.subarray(2, 5);

  const encoded = wasm.EncodedImage.create(input);

  try {
    assert.deepEqual(encoded.data(), new Uint8Array([1, 2, 3]));
  } finally {
    encoded.delete();
  }
});

// Output buffer ownership

test("Image.data returns an independent copy", () => {
  const image = createImage();

  try {
    const output = image.data();

    output.fill(0);

    assert.deepEqual(image.data(), createTestPixels());
  } finally {
    image.delete();
  }
});

test("EncodedImage.data returns an independent copy", () => {
  const { wasm } = context.corrupt;

  const input = new Uint8Array([1, 2, 3, 4, 5]);
  const encoded = wasm.EncodedImage.create(input);

  try {
    const output = encoded.data();

    output.fill(0);

    assert.deepEqual(encoded.data(), input);
  } finally {
    encoded.delete();
  }
});

test("successive Image.data calls return separate buffers", () => {
  const image = createImage();

  try {
    const first = image.data();
    const second = image.data();

    assert.notEqual(first, second);
    assert.notEqual(first.buffer, second.buffer);
    assert.deepEqual(first, second);

    first.fill(0);

    assert.deepEqual(second, createTestPixels());
  } finally {
    image.delete();
  }
});

test("successive EncodedImage.data calls return separate buffers", () => {
  const { wasm } = context.corrupt;

  const input = new Uint8Array([1, 2, 3, 4, 5]);
  const encoded = wasm.EncodedImage.create(input);

  try {
    const first = encoded.data();
    const second = encoded.data();

    assert.notEqual(first, second);
    assert.notEqual(first.buffer, second.buffer);
    assert.deepEqual(first, second);

    first.fill(0);

    assert.deepEqual(second, input);
  } finally {
    encoded.delete();
  }
});

test("previously returned pixels are unaffected by later effects", () => {
  const { wasm } = context.corrupt;
  const image = createImage();

  try {
    const original = image.data();

    wasm.invert(image);

    assert.deepEqual(original, createTestPixels());
    assert.notDeepEqual(original, image.data());
  } finally {
    image.delete();
  }
});

test("previously returned encoded bytes survive buffer resizing", () => {
  const { wasm } = context.corrupt;

  const input = new Uint8Array(256).fill(100);
  const encoded = wasm.EncodedImage.create(input);

  try {
    const original = encoded.data();

    wasm.duplicateBlocks(encoded, 16, 2, 58, undefined);

    assert.equal(encoded.data().length, 288);
    assert.equal(original.length, 256);
    assert.deepEqual(original, input);
  } finally {
    encoded.delete();
  }
});

// Object lifetime

test("pixel buffers remain valid after Image destruction", () => {
  const image = createImage();

  let output;

  try {
    output = image.data();
  } finally {
    image.delete();
  }

  assert.deepEqual(output, createTestPixels());

  output[0] = 42;

  assert.equal(output[0], 42);
});

test("encoded buffers remain valid after EncodedImage destruction", () => {
  const { wasm } = context.corrupt;

  const input = new Uint8Array([1, 2, 3, 4, 5]);
  const encoded = wasm.EncodedImage.create(input);

  let output;

  try {
    output = encoded.data();
  } finally {
    encoded.delete();
  }

  assert.deepEqual(output, input);
});

test("encoded images remain valid after source Image destruction", () => {
  const image = createImage();

  let encoded;

  try {
    encoded = image.encodePng();
  } finally {
    image.delete();
  }

  try {
    const decoded = encoded.decode();

    try {
      assert.deepEqual(decoded.data(), createTestPixels());
    } finally {
      decoded.delete();
    }
  } finally {
    encoded.delete();
  }
});

test("decoded images remain valid after source EncodedImage destruction", () => {
  const { wasm } = context.corrupt;
  const encoded = wasm.EncodedImage.create(context.bytes);

  let decoded;

  try {
    decoded = encoded.decode();
  } finally {
    encoded.delete();
  }

  try {
    assert.equal(decoded.width(), TEST_WIDTH);
    assert.equal(decoded.height(), TEST_HEIGHT);
    assert.deepEqual(decoded.data(), createTestPixels());
  } finally {
    decoded.delete();
  }
});

test("rejects method calls on a deleted Image", () => {
  const image = createImage();

  image.delete();

  assert.throws(() => image.data());
  assert.throws(() => image.width());
});

test("rejects method calls on a deleted EncodedImage", () => {
  const { wasm } = context.corrupt;

  const encoded = wasm.EncodedImage.create(new Uint8Array([1, 2, 3]));

  encoded.delete();

  assert.throws(() => encoded.data());
});

// Pipeline memory ownership

test("pipeline execution does not modify input bytes", () => {
  const { corrupt, bytes } = context;

  const input = bytes.slice();
  const original = input.slice();

  corrupt.runPipeline(input, [
    {
      type: "flip-encoded-bits",
      probability: 1,
      seed: 58,
    },
  ]);

  assert.deepEqual(input, original);
});

test("empty pipeline returns an independent buffer", () => {
  const { corrupt, bytes } = context;

  const input = bytes.slice();
  const original = input.slice();

  const result = corrupt.runPipeline(input, []);

  assert.notEqual(result.data.buffer, input.buffer);

  result.data.fill(0);

  assert.deepEqual(input, original);
});

test("decoded pipeline results are independent", () => {
  const { corrupt, bytes, pixels } = context;

  const first = corrupt.runPipeline(bytes, [{ type: "decode" }]);

  const second = corrupt.runPipeline(bytes, [{ type: "decode" }]);

  assert.notEqual(first.data.buffer, second.data.buffer);

  first.data.fill(0);

  assert.deepEqual(second.data, pixels);
});

test("encoded pipeline results are independent", () => {
  const { corrupt, bytes } = context;

  const first = corrupt.runPipeline(bytes, []);
  const second = corrupt.runPipeline(bytes, []);

  assert.notEqual(first.data.buffer, second.data.buffer);

  first.data.fill(0);

  assert.deepEqual(second.data, bytes);
});

test("failed pipelines do not modify input bytes", () => {
  const { corrupt, bytes } = context;

  const input = bytes.slice();
  const original = input.slice();

  assert.throws(() =>
    corrupt.runPipeline(input, [
      {
        type: "flip-encoded-bits",
        probability: 1,
        seed: 58,
      },
      { type: "invert" },
    ]),
  );

  assert.deepEqual(input, original);
});

// Repeated execution

test("repeated pipelines produce consistent results", () => {
  const { corrupt, bytes } = context;

  const pipeline = [
    { type: "decode" },
    {
      type: "flip-bits",
      probability: 0.5,
      seed: 58,
    },
    { type: "encode", format: "png" },
  ];

  const expected = corrupt.runPipeline(bytes, pipeline);

  for (let i = 0; i < 250; ++i) {
    const result = corrupt.runPipeline(bytes, pipeline);

    assert.deepEqual(result, expected);
  }
});

test("repeated object allocation and destruction remains functional", () => {
  const expected = createTestPixels();

  for (let i = 0; i < 500; ++i) {
    const image = createImage();

    try {
      assert.deepEqual(image.data(), expected);
    } finally {
      image.delete();
    }
  }
});

test("retained output survives subsequent allocations", () => {
  const { corrupt, bytes, pixels } = context;

  const retained = corrupt.runPipeline(bytes, [{ type: "decode" }]);

  for (let i = 0; i < 250; ++i) {
    corrupt.runPipeline(bytes, [
      { type: "decode" },
      { type: "invert" },
      { type: "encode", format: "png" },
    ]);
  }

  assert.deepEqual(retained.data, pixels);
});

test("module remains usable after repeated exceptions", () => {
  const { corrupt, bytes, pixels } = context;

  for (let i = 0; i < 50; ++i) {
    assert.throws(() => corrupt.runPipeline(bytes, [{ type: "invert" }]));
  }

  const result = corrupt.runPipeline(bytes, [{ type: "decode" }]);

  assert.deepEqual(result.data, pixels);
});

// WASM instance isolation

test("createCorrupt creates distinct WASM instances", async () => {
  const first = await createCorrupt();
  const second = await createCorrupt();

  assert.notEqual(first, second);
  assert.notEqual(first.wasm, second.wasm);
});

test("separate instances produce equivalent seeded results", async () => {
  const first = await createCorrupt();
  const second = await createCorrupt();

  const input = new Uint8Array(1024);

  const pipeline = [
    {
      type: "flip-encoded-bits",
      probability: 0.5,
      seed: 58,
    },
  ];

  assert.deepEqual(
    first.runPipeline(input, pipeline),
    second.runPipeline(input, pipeline),
  );
});

test("separate instances maintain independent filesystems", async () => {
  const first = await createCorrupt();
  const second = await createCorrupt();

  const path = "/instance-isolation.bin";

  const firstBytes = new Uint8Array([1, 2, 3]);
  const secondBytes = new Uint8Array([4, 5, 6]);

  first.wasm.FS.writeFile(path, firstBytes);

  try {
    assert.throws(() => second.wasm.FS.readFile(path));

    second.wasm.FS.writeFile(path, secondBytes);

    try {
      assert.deepEqual(first.wasm.FS.readFile(path), firstBytes);

      assert.deepEqual(second.wasm.FS.readFile(path), secondBytes);
    } finally {
      second.wasm.FS.unlink(path);
    }
  } finally {
    first.wasm.FS.unlink(path);
  }
});

test("effects in one instance do not affect another", async () => {
  const first = await createCorrupt();
  const second = await createCorrupt();

  const pixels = createTestPixels();

  const firstImage = first.wasm.Image.create(TEST_WIDTH, TEST_HEIGHT, pixels);

  try {
    const secondImage = second.wasm.Image.create(
      TEST_WIDTH,
      TEST_HEIGHT,
      pixels,
    );

    try {
      first.wasm.invert(firstImage);

      assert.notDeepEqual(firstImage.data(), pixels);
      assert.deepEqual(secondImage.data(), pixels);
    } finally {
      secondImage.delete();
    }
  } finally {
    firstImage.delete();
  }
});

// Dithering memory ownership

for (const [algorithm, enumName] of [
  ["ordered", "Ordered"],
  ["floyd-steinberg", "FloydSteinberg"],
  ["atkinson", "Atkinson"],
]) {
  test(`${algorithm} dithering does not modify input pixels`, () => {
    const { wasm } = context.corrupt;

    const pixels = createTestPixels();
    const original = pixels.slice();

    const image = createImage(pixels);

    try {
      wasm.dither(image, wasm.DitherAlgorithm[enumName], 2, true, 4);

      assert.deepEqual(pixels, original);
      assert.notDeepEqual(image.data(), original);
    } finally {
      image.delete();
    }
  });

  test(`${algorithm} dithering preserves previously returned pixels`, () => {
    const { wasm } = context.corrupt;
    const image = createImage();

    try {
      const original = image.data();

      wasm.dither(image, wasm.DitherAlgorithm[enumName], 2, true, 4);

      assert.deepEqual(original, createTestPixels());
      assert.notDeepEqual(original, image.data());
    } finally {
      image.delete();
    }
  });

  test(`${algorithm} dithered pixels survive Image destruction`, () => {
    const { corrupt, bytes } = context;
    const { wasm } = corrupt;

    const expected = corrupt.runPipeline(bytes, [
      { type: "decode" },
      { type: "dither", algorithm },
    ]);

    const image = createImage();

    let output;

    try {
      wasm.dither(image, wasm.DitherAlgorithm[enumName], 2, true, 4);

      output = image.data();
    } finally {
      image.delete();
    }

    assert.deepEqual(output, expected.data);

    output[0] = 58;

    assert.equal(output[0], 58);
  });

  test(`${algorithm} pipeline preserves input bytes`, () => {
    const { corrupt, bytes } = context;

    const input = bytes.slice();
    const original = input.slice();

    corrupt.runPipeline(input, [
      { type: "decode" },
      { type: "dither", algorithm },
      { type: "encode", format: "png" },
    ]);

    assert.deepEqual(input, original);
  });

  test(`${algorithm} pipeline results have independent buffers`, () => {
    const { corrupt, bytes } = context;

    const pipeline = [{ type: "decode" }, { type: "dither", algorithm }];

    const first = corrupt.runPipeline(bytes, pipeline);
    const second = corrupt.runPipeline(bytes, pipeline);

    const expected = second.data.slice();

    assert.equal(first.type, "decoded");
    assert.equal(second.type, "decoded");

    assert.notEqual(first.data, second.data);
    assert.notEqual(first.data.buffer, second.data.buffer);
    assert.deepEqual(first, second);

    first.data.fill(58);

    assert.deepEqual(second.data, expected);
  });

  test(`${algorithm} supports repeated pipeline execution`, () => {
    const { corrupt, bytes } = context;

    const pipeline = [
      { type: "decode" },
      {
        type: "dither",
        algorithm,
        levels: 4,
        monochrome: false,
      },
      { type: "encode", format: "png" },
    ];

    const expected = corrupt.runPipeline(bytes, pipeline);

    for (let i = 0; i < 250; ++i) {
      const result = corrupt.runPipeline(bytes, pipeline);

      assert.deepEqual(result, expected);
    }
  });
}

// Error diffusion buffer lifecycle

for (const algorithm of ["FloydSteinberg", "Atkinson"]) {
  test(`${algorithm} supports repeated allocation and destruction`, () => {
    const { wasm } = context.corrupt;

    const width = 31;
    const height = 17;

    const pixels = Uint8Array.from(
      { length: width * height * 4 },
      (_, i) => i % 256,
    );

    let expected;

    for (let i = 0; i < 250; ++i) {
      const image = wasm.Image.create(width, height, pixels);

      try {
        wasm.dither(image, wasm.DitherAlgorithm[algorithm], 4, false, 4);

        const result = image.data();

        if (i === 0) {
          expected = result.slice();
        }

        assert.deepEqual(result, expected);
      } finally {
        image.delete();
      }
    }
  });

  test(`${algorithm} handles changing image dimensions and color modes`, () => {
    const { wasm } = context.corrupt;

    const dimensions = [
      [1, 1],
      [1, 17],
      [17, 1],
      [2, 2],
      [31, 17],
      [128, 64],
      [3, 7],
    ];

    const expected = new Map();

    for (let iteration = 0; iteration < 5; ++iteration) {
      for (const [width, height] of dimensions) {
        for (const monochrome of [true, false]) {
          const pixels = Uint8Array.from(
            { length: width * height * 4 },
            (_, i) => i % 256,
          );

          const image = wasm.Image.create(width, height, pixels);

          try {
            wasm.dither(
              image,
              wasm.DitherAlgorithm[algorithm],
              4,
              monochrome,
              4,
            );

            const result = image.data();

            assert.equal(image.width(), width);
            assert.equal(image.height(), height);
            assert.equal(result.length, pixels.length);

            for (let i = 0; i < result.length; i += 4) {
              assert.equal(result[i + 3], pixels[i + 3]);

              for (let channel = 0; channel < 3; ++channel) {
                assert.ok([0, 85, 170, 255].includes(result[i + channel]));
              }

              if (monochrome) {
                assert.equal(result[i], result[i + 1]);
                assert.equal(result[i], result[i + 2]);
              }
            }

            const key = `${width}x${height}:${monochrome}`;

            if (iteration === 0) {
              expected.set(key, result.slice());
            } else {
              assert.deepEqual(result, expected.get(key));
            }
          } finally {
            image.delete();
          }
        }
      }
    }
  });

  test(`${algorithm} retained output survives subsequent allocations`, () => {
    const { wasm } = context.corrupt;

    const image = createImage();

    let retained;
    let expected;

    try {
      wasm.dither(image, wasm.DitherAlgorithm[algorithm], 2, true, 4);

      retained = image.data();
      expected = retained.slice();
    } finally {
      image.delete();
    }

    const width = 256;
    const height = 128;

    const pixels = Uint8Array.from(
      { length: width * height * 4 },
      (_, i) => i % 256,
    );

    for (let i = 0; i < 50; ++i) {
      const next = wasm.Image.create(width, height, pixels);

      try {
        wasm.dither(next, wasm.DitherAlgorithm[algorithm], 4, i % 2 === 0, 4);
      } finally {
        next.delete();
      }
    }

    assert.deepEqual(retained, expected);
  });
}

// Dithering failure recovery

test("failed dithering pipelines preserve input bytes", () => {
  const { corrupt, bytes } = context;

  const input = bytes.slice();
  const original = input.slice();

  assert.throws(() =>
    corrupt.runPipeline(input, [
      { type: "decode" },
      {
        type: "dither",
        algorithm: "floyd-steinberg",
      },
      {
        type: "dither",
        algorithm: "atkinson",
        levels: 0,
      },
    ]),
  );

  assert.deepEqual(input, original);
});

test("dithering remains functional after repeated exceptions", () => {
  const { corrupt, bytes } = context;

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

  for (let i = 0; i < 50; ++i) {
    assert.throws(() =>
      corrupt.runPipeline(bytes, [
        ...pipeline,
        {
          type: "dither",
          algorithm: "floyd-steinberg",
          levels: 0,
        },
      ]),
    );

    const result = corrupt.runPipeline(bytes, pipeline);

    assert.deepEqual(result, expected);
  }
});

// Dithering instance isolation

test("separate WASM instances produce equivalent dithering results", async () => {
  const first = context.corrupt;
  const second = await createCorrupt();

  const { bytes } = context;

  for (const algorithm of ["ordered", "floyd-steinberg", "atkinson"]) {
    const pipeline = [
      { type: "decode" },
      {
        type: "dither",
        algorithm,
        levels: 4,
        monochrome: false,
      },
    ];

    const firstResult = first.runPipeline(bytes, pipeline);
    const secondResult = second.runPipeline(bytes, pipeline);

    assert.deepEqual(firstResult, secondResult);

    assert.notEqual(firstResult.data.buffer, secondResult.data.buffer);

    firstResult.data.fill(58);

    assert.notDeepEqual(firstResult.data, secondResult.data);
  }
});

test("dithering in one WASM instance does not affect another", async () => {
  const first = context.corrupt;
  const second = await createCorrupt();

  const pixels = createTestPixels();

  const firstImage = first.wasm.Image.create(TEST_WIDTH, TEST_HEIGHT, pixels);

  try {
    const secondImage = second.wasm.Image.create(
      TEST_WIDTH,
      TEST_HEIGHT,
      pixels,
    );

    try {
      first.wasm.dither(
        firstImage,
        first.wasm.DitherAlgorithm.FloydSteinberg,
        2,
        true,
        4,
      );

      assert.notDeepEqual(firstImage.data(), pixels);
      assert.deepEqual(secondImage.data(), pixels);

      const retained = firstImage.data();

      second.wasm.dither(
        secondImage,
        second.wasm.DitherAlgorithm.Atkinson,
        4,
        false,
        4,
      );

      assert.deepEqual(firstImage.data(), retained);
    } finally {
      secondImage.delete();
    }
  } finally {
    firstImage.delete();
  }
});
