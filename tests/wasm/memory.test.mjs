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
