import { createCorrupt } from "../../typescript/index.js";

export const TEST_WIDTH = 2;
export const TEST_HEIGHT = 2;

export function createTestPixels() {
  return new Uint8Array([
    255,   0,   0, 255,
    0, 255,   0, 128,
    0,   0, 255,  64,
    128, 128, 128, 255,
  ]);
}

export async function createTestContext() {
  const corrupt = await createCorrupt();

  const pixels = createTestPixels();

  const image = corrupt.wasm.Image.create(
    TEST_WIDTH,
    TEST_HEIGHT,
    pixels,
  );

  try {
    const encoded = image.encodePng();

    try {
      return {
        corrupt,
        pixels,
        bytes: encoded.data(),
        width: TEST_WIDTH,
        height: TEST_HEIGHT,
      };
    } finally {
      encoded.delete();
    }
  } finally {
    image.delete();
  }
}
