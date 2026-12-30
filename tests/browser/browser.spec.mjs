import { test, expect } from "@playwright/test";

test.beforeEach(async ({ page }) => {
  await page.goto("/");
});

test("initializes WebAssembly in the browser", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const corrupt = await createCorrupt();

    return {
      runPipeline: typeof corrupt.runPipeline,
      image: typeof corrupt.wasm.Image.create,
      encodedImage: typeof corrupt.wasm.EncodedImage.create,
    };
  });

  expect(result).toEqual({
    runPipeline: "function",
    image: "function",
    encodedImage: "function",
  });
});

test("serves WASM with the correct MIME type", async ({ request }) => {
  const response = await request.get("/dist/build-wasm/corrupt.wasm");

  expect(response.ok()).toBe(true);

  expect(response.headers()["content-type"]).toBe("application/wasm");
});

test("executes an encoded pipeline in the browser", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const corrupt = await createCorrupt();

    const input = new Uint8Array([0, 1, 2, 255]);

    const result = corrupt.runPipeline(input, [
      {
        type: "flip-encoded-bits",
        probability: 1,
        seed: 58,
      },
    ]);

    return {
      type: result.type,
      data: Array.from(result.data),
      input: Array.from(input),
    };
  });

  expect(result).toEqual({
    type: "encoded",
    data: [255, 254, 253, 0],
    input: [0, 1, 2, 255],
  });
});

test("initializes using an explicit WASM URL", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const corrupt = await createCorrupt({
      wasmUrl: "/dist/build-wasm/corrupt.wasm",
    });

    const result = corrupt.runPipeline(new Uint8Array([0, 255]), [
      {
        type: "flip-encoded-bits",
        probability: 1,
        seed: 58,
      },
    ]);

    return Array.from(result.data);
  });

  expect(result).toEqual([255, 0]);
});

test("initializes using a preloaded WASM binary", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const response = await fetch("/dist/build-wasm/corrupt.wasm");

    if (!response.ok) {
      throw new Error("Failed to fetch WASM");
    }

    const wasmBinary = await response.arrayBuffer();

    const corrupt = await createCorrupt({
      wasmBinary,
      wasmUrl: "/nonexistent/corrupt.wasm",
    });

    const result = corrupt.runPipeline(new Uint8Array([0, 255]), [
      {
        type: "flip-encoded-bits",
        probability: 1,
        seed: 58,
      },
    ]);

    return Array.from(result.data);
  });

  expect(result).toEqual([255, 0]);
});

test("rejects an invalid WASM binary", async ({ page }) => {
  const rejected = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    try {
      await createCorrupt({
        wasmBinary: new Uint8Array([0, 1, 2, 3]),
      });

      return false;
    } catch {
      return true;
    }
  });

  expect(rejected).toBe(true);
});

test("rejects a nonexistent WASM URL", async ({ page }) => {
  const rejected = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    try {
      await createCorrupt({
        wasmUrl: "/nonexistent/corrupt.wasm",
      });

      return false;
    } catch {
      return true;
    }
  });

  expect(rejected).toBe(true);
});

test("executes a decoded image pipeline", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const corrupt = await createCorrupt();

    const image = corrupt.wasm.Image.create(
      2,
      1,
      new Uint8Array([255, 0, 0, 255, 0, 255, 0, 128]),
    );

    try {
      const encoded = image.encodePng();

      try {
        const result = corrupt.runPipeline(encoded.data(), [
          { type: "decode" },
          { type: "invert" },
        ]);

        return {
          type: result.type,
          width: result.width,
          height: result.height,
          data: Array.from(result.data),
        };
      } finally {
        encoded.delete();
      }
    } finally {
      image.delete();
    }
  });

  expect(result).toEqual({
    type: "decoded",
    width: 2,
    height: 1,
    data: [0, 255, 255, 255, 255, 0, 255, 128],
  });
});

test("renders decoded pipeline output onto a canvas", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const corrupt = await createCorrupt();

    const image = corrupt.wasm.Image.create(
      2,
      1,
      new Uint8Array([255, 0, 0, 255, 0, 255, 0, 255]),
    );

    try {
      const encoded = image.encodePng();

      try {
        const result = corrupt.runPipeline(encoded.data(), [
          { type: "decode" },
          { type: "invert" },
        ]);

        if (result.type !== "decoded") {
          throw new Error("Expected decoded output");
        }

        const canvas = document.querySelector("#output");

        canvas.width = result.width;
        canvas.height = result.height;

        const context = canvas.getContext("2d");

        const imageData = new ImageData(
          new Uint8ClampedArray(result.data),
          result.width,
          result.height,
        );

        context.putImageData(imageData, 0, 0);

        const rendered = context.getImageData(
          0,
          0,
          canvas.width,
          canvas.height,
        );

        return {
          width: canvas.width,
          height: canvas.height,
          data: Array.from(rendered.data),
        };
      } finally {
        encoded.delete();
      }
    } finally {
      image.delete();
    }
  });

  expect(result).toEqual({
    width: 2,
    height: 1,
    data: [0, 255, 255, 255, 255, 0, 255, 255],
  });
});

test("executes a pipeline in a Web Worker", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const worker = new Worker("/tests/browser/worker.mjs", { type: "module" });

    try {
      const result = await new Promise((resolve, reject) => {
        worker.onmessage = (event) => {
          if (event.data.type === "error") {
            reject(new Error(event.data.message));
            return;
          }

          resolve(event.data);
        };

        worker.onerror = (event) => {
          reject(new Error(event.message));
        };

        worker.postMessage({
          bytes: new Uint8Array([0, 1, 2, 255]),
          pipeline: [
            {
              type: "flip-encoded-bits",
              probability: 1,
              seed: 58,
            },
          ],
        });
      });

      return {
        type: result.type,
        data: Array.from(result.data),
        isUint8Array: result.data instanceof Uint8Array,
      };
    } finally {
      worker.terminate();
    }
  });

  expect(result).toEqual({
    type: "encoded",
    data: [255, 254, 253, 0],
    isUint8Array: true,
  });
});

test("reuses a Web Worker for multiple pipelines", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const worker = new Worker("/tests/browser/worker.mjs", { type: "module" });

    function execute(bytes, pipeline) {
      return new Promise((resolve, reject) => {
        worker.onmessage = (event) => {
          if (event.data.type === "error") {
            reject(new Error(event.data.message));
            return;
          }

          resolve(event.data);
        };

        worker.onerror = (event) => {
          reject(new Error(event.message));
        };

        worker.postMessage({
          bytes,
          pipeline,
        });
      });
    }

    try {
      const first = await execute(new Uint8Array([0, 255]), [
        {
          type: "flip-encoded-bits",
          probability: 1,
          seed: 58,
        },
      ]);

      const second = await execute(new Uint8Array([10, 20]), [
        {
          type: "flip-encoded-bits",
          probability: 1,
          seed: 58,
        },
      ]);

      return {
        first: Array.from(first.data),
        second: Array.from(second.data),
      };
    } finally {
      worker.terminate();
    }
  });

  expect(result).toEqual({
    first: [255, 0],
    second: [245, 235],
  });
});

test("creates independent browser module instances", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const first = await createCorrupt();
    const second = await createCorrupt();

    first.wasm.FS.writeFile("/instance-test.bin", new Uint8Array([1, 2, 3]));

    let isolated = false;

    try {
      second.wasm.FS.readFile("/instance-test.bin");
    } catch {
      isolated = true;
    }

    return {
      distinct: first.wasm !== second.wasm,
      isolated,
    };
  });

  expect(result).toEqual({
    distinct: true,
    isolated: true,
  });
});

// Dithering browser integration

for (const [algorithm, expected] of [
  ["ordered", [0, 255, 255, 0]],
  ["floyd-steinberg", [255, 0, 0, 255]],
  ["atkinson", [255, 0, 0, 255]],
]) {
  test(`executes ${algorithm} dithering in the browser`, async ({ page }) => {
    const result = await page.evaluate(async (algorithm) => {
      const { createCorrupt } = await import("/dist/typescript/index.js");

      const corrupt = await createCorrupt();

      const image = corrupt.wasm.Image.create(
        2,
        2,
        new Uint8Array([
          128, 128, 128, 255, 128, 128, 128, 128, 128, 128, 128, 58, 128, 128,
          128, 0,
        ]),
      );

      try {
        const encoded = image.encodePng();

        try {
          const result = corrupt.runPipeline(encoded.data(), [
            { type: "decode" },
            {
              type: "dither",
              algorithm,
              levels: 2,
              monochrome: true,
              matrixSize: 2,
            },
          ]);

          return {
            type: result.type,
            width: result.width,
            height: result.height,
            data: Array.from(result.data),
            isUint8Array: result.data instanceof Uint8Array,
          };
        } finally {
          encoded.delete();
        }
      } finally {
        image.delete();
      }
    }, algorithm);

    expect(result).toEqual({
      type: "decoded",
      width: 2,
      height: 2,
      data: [
        expected[0],
        expected[0],
        expected[0],
        255,
        expected[1],
        expected[1],
        expected[1],
        128,
        expected[2],
        expected[2],
        expected[2],
        58,
        expected[3],
        expected[3],
        expected[3],
        0,
      ],
      isUint8Array: true,
    });
  });
}

test("renders dithered pipeline output onto a canvas", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const corrupt = await createCorrupt();

    const image = corrupt.wasm.Image.create(
      2,
      2,
      new Uint8Array([
        128, 128, 128, 255, 128, 128, 128, 255, 128, 128, 128, 255, 128, 128,
        128, 255,
      ]),
    );

    try {
      const encoded = image.encodePng();

      try {
        const result = corrupt.runPipeline(encoded.data(), [
          { type: "decode" },
          {
            type: "dither",
            algorithm: "ordered",
            matrixSize: 2,
          },
        ]);

        if (result.type !== "decoded") {
          throw new Error("Expected decoded output");
        }

        const canvas = document.querySelector("#output");

        canvas.width = result.width;
        canvas.height = result.height;

        const context = canvas.getContext("2d");

        const imageData = new ImageData(
          new Uint8ClampedArray(result.data),
          result.width,
          result.height,
        );

        context.putImageData(imageData, 0, 0);

        const rendered = context.getImageData(
          0,
          0,
          canvas.width,
          canvas.height,
        );

        return {
          width: canvas.width,
          height: canvas.height,
          data: Array.from(rendered.data),
        };
      } finally {
        encoded.delete();
      }
    } finally {
      image.delete();
    }
  });

  expect(result).toEqual({
    width: 2,
    height: 2,
    data: [0, 0, 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0, 255],
  });
});

test("supports dithered PNG round trips in the browser", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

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

        const png = corrupt.runPipeline(bytes, [
          ...pipeline,
          { type: "encode", format: "png" },
        ]);

        const decoded = corrupt.runPipeline(png.data, [{ type: "decode" }]);

        return {
          encodedType: png.type,
          signature: Array.from(png.data.slice(0, 8)),
          decodedType: decoded.type,
          width: decoded.width,
          height: decoded.height,
          expected: Array.from(expected.data),
          actual: Array.from(decoded.data),
        };
      } finally {
        encoded.delete();
      }
    } finally {
      image.delete();
    }
  });

  expect(result.encodedType).toBe("encoded");

  expect(result.signature).toEqual([137, 80, 78, 71, 13, 10, 26, 10]);

  expect(result.decodedType).toBe("decoded");
  expect(result.width).toBe(2);
  expect(result.height).toBe(2);
  expect(result.actual).toEqual(result.expected);
});

// Dithering worker integration

test("executes dithering in a Web Worker", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const corrupt = await createCorrupt();

    const image = corrupt.wasm.Image.create(
      2,
      1,
      new Uint8Array([100, 100, 100, 58, 100, 100, 100, 123]),
    );

    let bytes;

    try {
      const encoded = image.encodePng();

      try {
        bytes = encoded.data();
      } finally {
        encoded.delete();
      }
    } finally {
      image.delete();
    }

    const worker = new Worker("/tests/browser/worker.mjs", {
      type: "module",
    });

    try {
      const result = await new Promise((resolve, reject) => {
        worker.onmessage = (event) => {
          if (event.data.type === "error") {
            reject(new Error(event.data.message));
            return;
          }

          resolve(event.data);
        };

        worker.onerror = (event) => {
          reject(new Error(event.message));
        };

        worker.postMessage({
          bytes,
          pipeline: [
            { type: "decode" },
            {
              type: "dither",
              algorithm: "floyd-steinberg",
            },
          ],
        });
      });

      return {
        type: result.type,
        width: result.width,
        height: result.height,
        data: Array.from(result.data),
        isUint8Array: result.data instanceof Uint8Array,
      };
    } finally {
      worker.terminate();
    }
  });

  expect(result).toEqual({
    type: "decoded",
    width: 2,
    height: 1,
    data: [0, 0, 0, 58, 255, 255, 255, 123],
    isUint8Array: true,
  });
});

test("reuses a Web Worker across dithering algorithms", async ({ page }) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const corrupt = await createCorrupt();

    const image = corrupt.wasm.Image.create(
      2,
      2,
      new Uint8Array([
        128, 128, 128, 255, 128, 128, 128, 128, 128, 128, 128, 58, 128, 128,
        128, 0,
      ]),
    );

    let bytes;

    try {
      const encoded = image.encodePng();

      try {
        bytes = encoded.data();
      } finally {
        encoded.delete();
      }
    } finally {
      image.delete();
    }

    const worker = new Worker("/tests/browser/worker.mjs", {
      type: "module",
    });

    function execute(pipeline) {
      return new Promise((resolve, reject) => {
        worker.onmessage = (event) => {
          if (event.data.type === "error") {
            reject(new Error(event.data.message));
            return;
          }

          resolve(event.data);
        };

        worker.onerror = (event) => {
          reject(new Error(event.message));
        };

        worker.postMessage({ bytes, pipeline });
      });
    }

    try {
      const results = [];

      for (const algorithm of [
        "ordered",
        "floyd-steinberg",
        "atkinson",
        "ordered",
      ]) {
        const pipeline = [
          { type: "decode" },
          {
            type: "dither",
            algorithm,
            matrixSize: 2,
          },
        ];

        const result = await execute(pipeline);

        results.push(result);
      }

      return {
        types: results.map((result) => result.type),
        outputs: results.map((result) => Array.from(result.data)),
        independentBuffers:
          new Set(results.map((result) => result.data.buffer)).size ===
          results.length,
      };
    } finally {
      worker.terminate();
    }
  });

  const ordered = [
    0, 0, 0, 255, 255, 255, 255, 128, 255, 255, 255, 58, 0, 0, 0, 0,
  ];

  const diffusion = [
    255, 255, 255, 255, 0, 0, 0, 128, 0, 0, 0, 58, 255, 255, 255, 0,
  ];

  expect(result.types).toEqual(["decoded", "decoded", "decoded", "decoded"]);

  expect(result.outputs).toEqual([ordered, diffusion, diffusion, ordered]);

  expect(result.independentBuffers).toBe(true);
});

test("dithering produces identical browser and worker results", async ({
  page,
}) => {
  const results = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const corrupt = await createCorrupt();

    const width = 31;
    const height = 17;

    const pixels = Uint8Array.from(
      { length: width * height * 4 },
      (_, i) => i % 256,
    );

    const image = corrupt.wasm.Image.create(width, height, pixels);

    let bytes;

    try {
      const encoded = image.encodePng();

      try {
        bytes = encoded.data();
      } finally {
        encoded.delete();
      }
    } finally {
      image.delete();
    }

    const worker = new Worker("/tests/browser/worker.mjs", {
      type: "module",
    });

    function execute(pipeline) {
      return new Promise((resolve, reject) => {
        worker.onmessage = (event) => {
          if (event.data.type === "error") {
            reject(new Error(event.data.message));
            return;
          }

          resolve(event.data);
        };

        worker.onerror = (event) => {
          reject(new Error(event.message));
        };

        worker.postMessage({ bytes, pipeline });
      });
    }

    try {
      const results = [];

      for (const algorithm of ["ordered", "floyd-steinberg", "atkinson"]) {
        for (const monochrome of [true, false]) {
          const pipeline = [
            { type: "decode" },
            {
              type: "dither",
              algorithm,
              levels: 4,
              monochrome,
              matrixSize: 8,
            },
          ];

          const main = corrupt.runPipeline(bytes, pipeline);
          const background = await execute(pipeline);

          results.push({
            algorithm,
            monochrome,
            mainType: main.type,
            workerType: background.type,
            dimensionsMatch:
              main.width === background.width &&
              main.height === background.height,
            pixelsMatch:
              main.data.length === background.data.length &&
              main.data.every(
                (value, index) => value === background.data[index],
              ),
            isUint8Array: background.data instanceof Uint8Array,
          });
        }
      }

      return results;
    } finally {
      worker.terminate();
    }
  });

  expect(results).toHaveLength(6);

  for (const result of results) {
    expect(result.mainType).toBe("decoded");
    expect(result.workerType).toBe("decoded");
    expect(result.dimensionsMatch).toBe(true);
    expect(result.pixelsMatch).toBe(true);
    expect(result.isUint8Array).toBe(true);
  }
});

test("supports encoded dithering output from a Web Worker", async ({
  page,
}) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const corrupt = await createCorrupt();

    const image = corrupt.wasm.Image.create(
      2,
      2,
      new Uint8Array([
        128, 128, 128, 255, 128, 128, 128, 128, 128, 128, 128, 58, 128, 128,
        128, 0,
      ]),
    );

    let bytes;

    try {
      const encoded = image.encodePng();

      try {
        bytes = encoded.data();
      } finally {
        encoded.delete();
      }
    } finally {
      image.delete();
    }

    const worker = new Worker("/tests/browser/worker.mjs", {
      type: "module",
    });

    try {
      const result = await new Promise((resolve, reject) => {
        worker.onmessage = (event) => {
          if (event.data.type === "error") {
            reject(new Error(event.data.message));
            return;
          }

          resolve(event.data);
        };

        worker.onerror = (event) => {
          reject(new Error(event.message));
        };

        worker.postMessage({
          bytes,
          pipeline: [
            { type: "decode" },
            {
              type: "dither",
              algorithm: "ordered",
              matrixSize: 2,
            },
            { type: "encode", format: "png" },
          ],
        });
      });

      const decoded = corrupt.runPipeline(result.data, [{ type: "decode" }]);

      return {
        encodedType: result.type,
        signature: Array.from(result.data.slice(0, 8)),
        isUint8Array: result.data instanceof Uint8Array,
        decodedType: decoded.type,
        width: decoded.width,
        height: decoded.height,
        data: Array.from(decoded.data),
      };
    } finally {
      worker.terminate();
    }
  });

  expect(result).toEqual({
    encodedType: "encoded",
    signature: [137, 80, 78, 71, 13, 10, 26, 10],
    isUint8Array: true,
    decodedType: "decoded",
    width: 2,
    height: 2,
    data: [0, 0, 0, 255, 255, 255, 255, 128, 255, 255, 255, 58, 0, 0, 0, 0],
  });
});

test("Web Worker recovers after invalid dithering configurations", async ({
  page,
}) => {
  const result = await page.evaluate(async () => {
    const { createCorrupt } = await import("/dist/typescript/index.js");

    const corrupt = await createCorrupt();

    const image = corrupt.wasm.Image.create(
      2,
      1,
      new Uint8Array([120, 120, 120, 58, 120, 120, 120, 123]),
    );

    let bytes;

    try {
      const encoded = image.encodePng();

      try {
        bytes = encoded.data();
      } finally {
        encoded.delete();
      }
    } finally {
      image.delete();
    }

    const worker = new Worker("/tests/browser/worker.mjs", {
      type: "module",
    });

    function execute(pipeline) {
      return new Promise((resolve, reject) => {
        worker.onmessage = (event) => {
          resolve(event.data);
        };

        worker.onerror = (event) => {
          reject(new Error(event.message));
        };

        worker.postMessage({ bytes, pipeline });
      });
    }

    try {
      const pipeline = [
        { type: "decode" },
        {
          type: "dither",
          algorithm: "atkinson",
        },
      ];

      const before = await execute(pipeline);

      const invalidAlgorithm = await execute([
        { type: "decode" },
        {
          type: "dither",
          algorithm: "unknown",
        },
      ]);

      const invalidLevels = await execute([
        { type: "decode" },
        {
          type: "dither",
          algorithm: "atkinson",
          levels: 0,
        },
      ]);

      const invalidRepresentation = await execute([{ type: "dither" }]);

      const after = await execute(pipeline);

      return {
        beforeType: before.type,
        before: Array.from(before.data),
        errors: [
          invalidAlgorithm.type,
          invalidLevels.type,
          invalidRepresentation.type,
        ],
        afterType: after.type,
        after: Array.from(after.data),
      };
    } finally {
      worker.terminate();
    }
  });

  expect(result).toEqual({
    beforeType: "decoded",
    before: [0, 0, 0, 58, 255, 255, 255, 123],
    errors: ["error", "error", "error"],
    afterType: "decoded",
    after: [0, 0, 0, 58, 255, 255, 255, 123],
  });
});
