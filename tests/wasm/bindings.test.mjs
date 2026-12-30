import assert from "node:assert/strict";
import { test, before } from "node:test";

import {
  createTestContext,
  createTestPixels,
  TEST_WIDTH,
  TEST_HEIGHT,
} from "./helpers.mjs";

let wasm;

before(async () => {
  const { corrupt } = await createTestContext();
  wasm = corrupt.wasm;
});

function createImage() {
  return wasm.Image.create(TEST_WIDTH, TEST_HEIGHT, createTestPixels());
}

// Image bindings

test("creates an image from RGBA pixels", () => {
  const image = createImage();

  try {
    assert.equal(image.width(), TEST_WIDTH);
    assert.equal(image.height(), TEST_HEIGHT);
    assert.deepEqual(image.data(), createTestPixels());
  } finally {
    image.delete();
  }
});

test("rejects invalid image dimensions", () => {
  assert.throws(() => wasm.Image.create(0, 2, createTestPixels()));

  assert.throws(() => wasm.Image.create(-1, 2, createTestPixels()));
});

test("rejects incorrect RGBA buffer length", () => {
  assert.throws(() => wasm.Image.create(2, 2, new Uint8Array(15)));
});

test("rejects non-Uint8Array image input", () => {
  assert.throws(() => wasm.Image.create(2, 2, Array(16).fill(0)));
});

// EncodedImage bindings

test("creates an encoded image from arbitrary bytes", () => {
  const input = new Uint8Array([0, 1, 2, 3, 255]);
  const encoded = wasm.EncodedImage.create(input);

  try {
    assert.deepEqual(encoded.data(), input);
  } finally {
    encoded.delete();
  }
});

test("rejects non-Uint8Array encoded input", () => {
  assert.throws(() => wasm.EncodedImage.create([0, 1, 2, 3]));
});

test("rejects decoding invalid encoded data", () => {
  const encoded = wasm.EncodedImage.create(new Uint8Array([1, 2, 3, 4]));

  try {
    assert.throws(() => encoded.decode());
  } finally {
    encoded.delete();
  }
});

// Encoding bindings

test("encodes and decodes PNG directly", () => {
  const image = createImage();

  try {
    const encoded = image.encodePng();

    try {
      assert.deepEqual(
        encoded.data().slice(0, 8),
        new Uint8Array([137, 80, 78, 71, 13, 10, 26, 10]),
      );

      const decoded = encoded.decode();

      try {
        assert.equal(decoded.width(), TEST_WIDTH);
        assert.equal(decoded.height(), TEST_HEIGHT);
        assert.deepEqual(decoded.data(), createTestPixels());
      } finally {
        decoded.delete();
      }
    } finally {
      encoded.delete();
    }
  } finally {
    image.delete();
  }
});

test("encodes and decodes JPEG directly", () => {
  const image = createImage();

  try {
    const encoded = image.encodeJpeg(90);

    try {
      assert.deepEqual(
        encoded.data().slice(0, 2),
        new Uint8Array([0xff, 0xd8]),
      );

      const decoded = encoded.decode();

      try {
        assert.equal(decoded.width(), TEST_WIDTH);
        assert.equal(decoded.height(), TEST_HEIGHT);

        const pixels = decoded.data();

        for (let i = 3; i < pixels.length; i += 4) {
          assert.equal(pixels[i], 255);
        }
      } finally {
        decoded.delete();
      }
    } finally {
      encoded.delete();
    }
  } finally {
    image.delete();
  }
});

test("rejects invalid JPEG quality", () => {
  const image = createImage();

  try {
    assert.throws(() => image.encodeJpeg(0));
    assert.throws(() => image.encodeJpeg(101));
  } finally {
    image.delete();
  }
});

// Decoded effect bindings

test("inverts an image directly", () => {
  const image = createImage();

  try {
    wasm.invert(image);

    assert.deepEqual(
      image.data(),
      new Uint8Array([
        0, 255, 255, 255, 255, 0, 255, 128, 255, 255, 0, 64, 127, 127, 127, 255,
      ]),
    );
  } finally {
    image.delete();
  }
});

test("flips RGB bits directly", () => {
  const image = createImage();
  const inverted = createImage();

  try {
    wasm.flipBits(image, 1, 58);
    wasm.invert(inverted);

    assert.deepEqual(image.data(), inverted.data());
  } finally {
    inverted.delete();
    image.delete();
  }
});

test("shifts red and blue channels directly", () => {
  const image = createImage();

  try {
    wasm.shiftRBChannels(image, 1);

    assert.deepEqual(
      image.data(),
      new Uint8Array([
        0, 0, 0, 255, 0, 255, 0, 128, 128, 0, 255, 64, 128, 128, 255, 255,
      ]),
    );
  } finally {
    image.delete();
  }
});

// Enum bindings

test("exposes distinct scanline direction enum values", () => {
  const { Horizontal, Vertical, Both } = wasm.ScanlineDirection;

  assert.equal(typeof Horizontal.value, "number");
  assert.equal(typeof Vertical.value, "number");
  assert.equal(typeof Both.value, "number");

  assert.equal(new Set([Horizontal.value, Vertical.value, Both.value]).size, 3);
});

for (const direction of ["Horizontal", "Vertical", "Both"]) {
  test(`accepts ${direction} scanline enum`, () => {
    const image = createImage();

    try {
      wasm.shiftScanlines(
        image,
        1,
        1,
        1,
        58,
        wasm.ScanlineDirection[direction],
      );

      assert.equal(image.width(), TEST_WIDTH);
      assert.equal(image.height(), TEST_HEIGHT);
      assert.equal(image.data().length, 16);
    } finally {
      image.delete();
    }
  });
}

test("sorts pixels directly using an enum", () => {
  const image = createImage();

  try {
    wasm.sortPixels(image, 0, 255, false, wasm.ScanlineDirection.Horizontal);

    assert.deepEqual(
      image.data(),
      new Uint8Array([
        0, 255, 0, 128, 255, 0, 0, 255, 128, 128, 128, 255, 0, 0, 255, 64,
      ]),
    );
  } finally {
    image.delete();
  }
});

// Raw encoded effect bindings

test("flips encoded bits directly", () => {
  const encoded = wasm.EncodedImage.create(new Uint8Array([0, 1, 2, 3, 4, 5]));

  try {
    wasm.flipEncodedBits(encoded, 1, 58, {
      begin: 2,
      end: 4,
    });

    assert.deepEqual(encoded.data(), new Uint8Array([0, 1, 253, 252, 4, 5]));
  } finally {
    encoded.delete();
  }
});

for (const range of [null, undefined]) {
  test(`accepts ${range} as an optional byte range`, () => {
    const encoded = wasm.EncodedImage.create(new Uint8Array([0, 1, 2, 255]));

    try {
      wasm.flipEncodedBits(encoded, 1, 58, range);

      assert.deepEqual(encoded.data(), new Uint8Array([255, 254, 253, 0]));
    } finally {
      encoded.delete();
    }
  });
}

test("replaces encoded bytes directly", () => {
  const input = new Uint8Array(256).fill(100);
  const encoded = wasm.EncodedImage.create(input);

  try {
    wasm.replaceBytes(encoded, 1, 58, {
      begin: 64,
      end: 192,
    });

    const result = encoded.data();

    assert.equal(result.length, input.length);

    assert.deepEqual(result.slice(0, 64), input.slice(0, 64));

    assert.deepEqual(result.slice(192), input.slice(192));

    assert.notDeepEqual(result.slice(64, 192), input.slice(64, 192));
  } finally {
    encoded.delete();
  }
});

test("swaps encoded blocks directly", () => {
  const input = Uint8Array.from({ length: 256 }, (_, i) => i);

  const encoded = wasm.EncodedImage.create(input);

  try {
    wasm.swapBlocks(encoded, 16, 1, 58, undefined);

    const result = encoded.data();

    assert.equal(result.length, input.length);
    assert.notDeepEqual(result, input);
    assert.deepEqual(result.slice().sort(), input);
  } finally {
    encoded.delete();
  }
});

test("duplicates encoded blocks directly", () => {
  const encoded = wasm.EncodedImage.create(new Uint8Array(256));

  try {
    wasm.duplicateBlocks(encoded, 16, 2, 58, undefined);

    assert.equal(encoded.data().length, 288);
  } finally {
    encoded.delete();
  }
});

test("deletes encoded blocks directly", () => {
  const encoded = wasm.EncodedImage.create(new Uint8Array(256));

  try {
    wasm.deleteBlocks(encoded, 16, 2, 58, undefined);

    assert.equal(encoded.data().length, 224);
  } finally {
    encoded.delete();
  }
});

// JPEG-aware effect bindings

for (const effect of ["flipJpegBits", "replaceJpegBytes"]) {
  test(`executes ${effect} directly`, () => {
    const input = new Uint8Array([
      0xff, 0xd8, 0xff, 0xda, 0x00, 0x02, 0x12, 0x34, 0xff, 0x00, 0x56, 0x78,
      0xff, 0xd0, 0x9a, 0xbc, 0xff, 0xd9,
    ]);

    const encoded = wasm.EncodedImage.create(input);

    try {
      wasm[effect](encoded, 1, 58);

      const result = encoded.data();

      assert.equal(result.length, input.length);
      assert.notDeepEqual(result, input);

      for (const index of [0, 1, 2, 3, 4, 5, 8, 9, 12, 13, 16, 17]) {
        assert.equal(result[index], input[index]);
      }

      for (const index of [6, 7, 10, 11, 14, 15]) {
        assert.notEqual(result[index], 0xff);
      }
    } finally {
      encoded.delete();
    }
  });
}

// Virtual filesystem bindings

test("writes and reads files through the virtual filesystem", () => {
  const path = "/test-bytes.bin";
  const input = new Uint8Array([1, 2, 3, 4, 5]);

  wasm.FS.writeFile(path, input);

  try {
    assert.deepEqual(wasm.FS.readFile(path), input);
  } finally {
    wasm.FS.unlink(path);
  }
});

test("saves and loads decoded images through the filesystem", () => {
  const path = "/test-image.png";
  const image = createImage();

  try {
    image.savePng(path);

    try {
      const loaded = wasm.Image.load(path);

      try {
        assert.equal(loaded.width(), TEST_WIDTH);
        assert.equal(loaded.height(), TEST_HEIGHT);
        assert.deepEqual(loaded.data(), createTestPixels());
      } finally {
        loaded.delete();
      }
    } finally {
      wasm.FS.unlink(path);
    }
  } finally {
    image.delete();
  }
});

test("saves and loads encoded images through the filesystem", () => {
  const path = "/test-encoded.bin";
  const input = new Uint8Array([1, 2, 3, 4, 5]);
  const encoded = wasm.EncodedImage.create(input);

  try {
    encoded.save(path);

    try {
      const loaded = wasm.EncodedImage.load(path);

      try {
        assert.deepEqual(loaded.data(), input);
      } finally {
        loaded.delete();
      }
    } finally {
      wasm.FS.unlink(path);
    }
  } finally {
    encoded.delete();
  }
});

test("rejects loading nonexistent files", () => {
  assert.throws(() => wasm.Image.load("/nonexistent-image.png"));

  assert.throws(() => wasm.EncodedImage.load("/nonexistent-image.bin"));
});

// Direct pipeline binding

test("executes a pipeline without the TypeScript wrapper", () => {
  const input = new Uint8Array([0, 1, 2, 255]);

  const result = wasm.runPipeline(input, [
    {
      type: "flip-encoded-bits",
      probability: 1,
      seed: 58,
    },
  ]);

  assert.equal(result.type, "encoded");

  assert.deepEqual(result.data, new Uint8Array([255, 254, 253, 0]));
});

test("rejects missing required low-level parameters", () => {
  assert.throws(() =>
    wasm.runPipeline(new Uint8Array([1, 2, 3]), [
      { type: "flip-encoded-bits" },
    ]),
  );
});

// Binding parameter validation

test("rejects invalid byte range values", () => {
  const encoded = wasm.EncodedImage.create(new Uint8Array(16));

  try {
    for (const range of [
      { begin: -1, end: 8 },
      { begin: 0.5, end: 8 },
      { begin: 0, end: 17 },
      { begin: 8, end: 4 },
      { begin: "0", end: 8 },
      { begin: 0, end: Infinity },
      { begin: 0 },
    ]) {
      assert.throws(() => wasm.flipEncodedBits(encoded, 1, 58, range));
    }
  } finally {
    encoded.delete();
  }
});

test("rejects invalid block size types", () => {
  const encoded = wasm.EncodedImage.create(new Uint8Array(256));

  try {
    for (const blockSize of [-1, 1.5, NaN, Infinity, "16"]) {
      assert.throws(() =>
        wasm.swapBlocks(encoded, blockSize, 1, 58, undefined),
      );
    }
  } finally {
    encoded.delete();
  }
});

// Dithering bindings

test("exposes the direct dithering function", () => {
  assert.equal(typeof wasm.dither, "function");
});

test("exposes distinct dithering algorithm enum values", () => {
  const { Ordered, FloydSteinberg, Atkinson } = wasm.DitherAlgorithm;

  assert.equal(typeof Ordered.value, "number");
  assert.equal(typeof FloydSteinberg.value, "number");
  assert.equal(typeof Atkinson.value, "number");

  assert.equal(
    new Set([Ordered.value, FloydSteinberg.value, Atkinson.value]).size,
    3,
  );
});

for (const algorithm of ["Ordered", "FloydSteinberg", "Atkinson"]) {
  test(`accepts ${algorithm} dithering enum`, () => {
    const image = createImage();

    try {
      wasm.dither(image, wasm.DitherAlgorithm[algorithm], 2, true, 4);

      assert.equal(image.width(), TEST_WIDTH);
      assert.equal(image.height(), TEST_HEIGHT);
      assert.equal(image.data().length, 16);
    } finally {
      image.delete();
    }
  });
}

test("applies ordered Bayer dithering directly", () => {
  const image = wasm.Image.create(
    2,
    2,
    new Uint8Array([
      128, 128, 128, 255, 128, 128, 128, 128, 128, 128, 128, 58, 128, 128, 128,
      0,
    ]),
  );

  try {
    wasm.dither(image, wasm.DitherAlgorithm.Ordered, 2, true, 2);

    assert.deepEqual(
      image.data(),
      new Uint8Array([
        0, 0, 0, 255, 255, 255, 255, 128, 255, 255, 255, 58, 0, 0, 0, 0,
      ]),
    );
  } finally {
    image.delete();
  }
});

test("applies Floyd-Steinberg dithering directly", () => {
  const image = wasm.Image.create(
    2,
    1,
    new Uint8Array([100, 100, 100, 58, 100, 100, 100, 123]),
  );

  try {
    wasm.dither(image, wasm.DitherAlgorithm.FloydSteinberg, 2, true, 4);

    assert.deepEqual(
      image.data(),
      new Uint8Array([0, 0, 0, 58, 255, 255, 255, 123]),
    );
  } finally {
    image.delete();
  }
});

test("applies Atkinson dithering directly", () => {
  const image = wasm.Image.create(
    2,
    1,
    new Uint8Array([120, 120, 120, 58, 120, 120, 120, 123]),
  );

  try {
    wasm.dither(image, wasm.DitherAlgorithm.Atkinson, 2, true, 4);

    assert.deepEqual(
      image.data(),
      new Uint8Array([0, 0, 0, 58, 255, 255, 255, 123]),
    );
  } finally {
    image.delete();
  }
});

for (const matrixSize of [2, 4, 8]) {
  test(`accepts ordered dithering matrix size ${matrixSize}`, () => {
    const image = createImage();

    try {
      wasm.dither(image, wasm.DitherAlgorithm.Ordered, 2, true, matrixSize);

      const result = image.data();

      assert.equal(result.length, 16);

      for (let i = 0; i < result.length; i += 4) {
        assert.ok([0, 255].includes(result[i]));
        assert.equal(result[i], result[i + 1]);
        assert.equal(result[i], result[i + 2]);
      }
    } finally {
      image.delete();
    }
  });
}

test("forwards the ordered dithering matrix size", () => {
  const pixels = new Uint8Array([
    48, 48, 48, 255, 48, 48, 48, 255, 48, 48, 48, 255, 48, 48, 48, 255,
  ]);

  const first = wasm.Image.create(2, 2, pixels);
  const second = wasm.Image.create(2, 2, pixels);

  try {
    wasm.dither(first, wasm.DitherAlgorithm.Ordered, 2, true, 2);

    wasm.dither(second, wasm.DitherAlgorithm.Ordered, 2, true, 4);

    assert.deepEqual(
      first.data(),
      new Uint8Array([
        0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255, 255, 0, 0, 0, 255,
      ]),
    );

    assert.deepEqual(
      second.data(),
      new Uint8Array([0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255]),
    );
  } finally {
    second.delete();
    first.delete();
  }
});

for (const algorithm of ["Ordered", "FloydSteinberg", "Atkinson"]) {
  test(`${algorithm} dithering produces monochrome pixels`, () => {
    const image = createImage();

    try {
      wasm.dither(image, wasm.DitherAlgorithm[algorithm], 2, true, 4);

      const result = image.data();

      for (let i = 0; i < result.length; i += 4) {
        assert.equal(result[i], result[i + 1]);
        assert.equal(result[i], result[i + 2]);
        assert.ok([0, 255].includes(result[i]));
      }
    } finally {
      image.delete();
    }
  });

  test(`${algorithm} dithering preserves primary colors in RGB mode`, () => {
    const pixels = new Uint8Array([
      255, 0, 0, 58, 0, 255, 0, 123, 0, 0, 255, 255,
    ]);

    const image = wasm.Image.create(3, 1, pixels);

    try {
      wasm.dither(image, wasm.DitherAlgorithm[algorithm], 2, false, 4);

      assert.deepEqual(image.data(), pixels);
    } finally {
      image.delete();
    }
  });

  test(`${algorithm} dithering preserves alpha in both color modes`, () => {
    const pixels = createTestPixels();

    for (const monochrome of [true, false]) {
      const image = createImage();

      try {
        wasm.dither(image, wasm.DitherAlgorithm[algorithm], 4, monochrome, 4);

        const result = image.data();

        for (let i = 3; i < result.length; i += 4) {
          assert.equal(result[i], pixels[i]);
        }
      } finally {
        image.delete();
      }
    }
  });

  test(`${algorithm} dithering supports four quantization levels`, () => {
    const allowed = [0, 85, 170, 255];

    for (const monochrome of [true, false]) {
      const image = createImage();

      try {
        wasm.dither(image, wasm.DitherAlgorithm[algorithm], 4, monochrome, 4);

        const result = image.data();

        for (let i = 0; i < result.length; i += 4) {
          for (let channel = 0; channel < 3; ++channel) {
            assert.ok(allowed.includes(result[i + channel]));
          }
        }
      } finally {
        image.delete();
      }
    }
  });

  test(`${algorithm} dithering preserves RGB pixels at 256 levels`, () => {
    const image = createImage();

    try {
      wasm.dither(image, wasm.DitherAlgorithm[algorithm], 256, false, 4);

      assert.deepEqual(image.data(), createTestPixels());
    } finally {
      image.delete();
    }
  });

  test(`${algorithm} dithering is deterministic`, () => {
    const first = createImage();
    const second = createImage();

    try {
      wasm.dither(first, wasm.DitherAlgorithm[algorithm], 4, false, 4);

      wasm.dither(second, wasm.DitherAlgorithm[algorithm], 4, false, 4);

      assert.deepEqual(first.data(), second.data());
    } finally {
      second.delete();
      first.delete();
    }
  });

  test(`${algorithm} dithering rejects invalid levels without mutation`, () => {
    const image = createImage();

    try {
      for (const levels of [-1, 0, 1, 257]) {
        assert.throws(() =>
          wasm.dither(image, wasm.DitherAlgorithm[algorithm], levels, true, 4),
        );

        assert.deepEqual(image.data(), createTestPixels());
      }
    } finally {
      image.delete();
    }
  });
}

test("ordered dithering rejects invalid matrix sizes without mutation", () => {
  const image = createImage();

  try {
    for (const matrixSize of [-1, 0, 1, 3, 5, 16]) {
      assert.throws(() =>
        wasm.dither(image, wasm.DitherAlgorithm.Ordered, 2, true, matrixSize),
      );

      assert.deepEqual(image.data(), createTestPixels());
    }
  } finally {
    image.delete();
  }
});

for (const algorithm of ["FloydSteinberg", "Atkinson"]) {
  test(`${algorithm} dithering ignores the matrix size`, () => {
    const first = createImage();
    const second = createImage();

    try {
      wasm.dither(first, wasm.DitherAlgorithm[algorithm], 2, true, 4);

      wasm.dither(second, wasm.DitherAlgorithm[algorithm], 2, true, 0);

      assert.deepEqual(first.data(), second.data());
    } finally {
      second.delete();
      first.delete();
    }
  });
}

test("direct dithering requires all five arguments", () => {
  const image = createImage();

  try {
    assert.throws(() =>
      wasm.dither(image, wasm.DitherAlgorithm.Ordered, 2, true),
    );

    assert.deepEqual(image.data(), createTestPixels());
  } finally {
    image.delete();
  }
});
