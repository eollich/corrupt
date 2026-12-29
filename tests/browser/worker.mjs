import { createCorrupt } from "/dist/typescript/index.js";

const initialization = createCorrupt();

self.addEventListener("message", async (event) => {
  try {
    const corrupt = await initialization;

    const { bytes, pipeline } = event.data;

    const result = corrupt.runPipeline(bytes, pipeline);

    self.postMessage(result, [result.data.buffer]);
  } catch (error) {
    self.postMessage({
      type: "error",
      message: String(error),
    });
  }
});
