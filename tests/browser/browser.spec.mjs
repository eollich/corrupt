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
