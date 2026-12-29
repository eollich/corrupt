import {
  createCorrupt,
  DEFAULT_SEED,
  EFFECT_DEFAULTS,
  ENCODING_DEFAULTS,
  normalizeStep,
  normalizePipeline,
} from "corrupt";

import type {
  Corrupt,
  CorruptOptions,
  UnifiedPipeline,
  PipelineStep,
  PipelineResult,
  DecodedResult,
  EncodedResult,
  ByteRange,
  ScanlineDirection,
  WasmModule,
  WasmModuleOptions,
  WasmImage,
  WasmEncodedImage,
  WasmPipeline,
  WasmPipelineStep,
} from "corrupt";

const options: CorruptOptions = {
  wasmUrl: new URL("./corrupt.wasm", import.meta.url),
};

const wasmOptions: WasmModuleOptions = {
  locateFile: (path, prefix) => prefix + path,
};

const corrupt: Corrupt = await createCorrupt(options);

const wasm: WasmModule = corrupt.wasm;

const direction: ScanlineDirection = "horizontal";

const range: ByteRange = {
  begin: 0,
  end: 16,
};

const step: PipelineStep = {
  type: "flip-encoded-bits",
  probability: 0.01,
  seed: DEFAULT_SEED,
  range,
};

const pipeline: UnifiedPipeline = [
  step,
  { type: "decode" },
  {
    type: "scanlines",
    direction,
    seed: 58,
  },
  {
    type: "encode",
    format: "jpeg",
    quality: 90,
  },
];

const normalizedStep: WasmPipelineStep = normalizeStep(step);

const normalizedPipeline: WasmPipeline = normalizePipeline(pipeline);

const input = new Uint8Array(16);

const result: PipelineResult = corrupt.runPipeline(input, pipeline);

if (result.type === "decoded") {
  const decoded: DecodedResult = result;

  const width: number = decoded.width;
  const height: number = decoded.height;
  const pixels: Uint8Array = decoded.data;
} else {
  const encoded: EncodedResult = result;

  const bytes: Uint8Array = encoded.data;

  // @ts-expect-error Encoded results have no width.
  encoded.width;
}

const image: WasmImage = wasm.Image.create(
  1,
  1,
  new Uint8Array([255, 0, 0, 255]),
);

const encodedImage: WasmEncodedImage = image.encodePng();

encodedImage.delete();
image.delete();

const probability: number = EFFECT_DEFAULTS["flip-bits"].probability;

const quality: number = ENCODING_DEFAULTS.jpeg.quality;

// @ts-expect-error Unknown pipeline step.
const invalidStep: PipelineStep = { type: "unknown" };

const invalidProbability: PipelineStep = {
  type: "flip-bits",
  // @ts-expect-error Probability must be a number.
  probability: "0.5",
};

// @ts-expect-error Invalid scanline direction.
const invalidDirection: ScanlineDirection = "diagonal";

// @ts-expect-error WASM URL must be a string or URL.
const invalidOptions: CorruptOptions = { wasmUrl: 123 };

const invalidEncoding: PipelineStep = {
  type: "encode",
  format: "jpeg",
  // @ts-expect-error JPEG quality must be a number.
  quality: "90",
};

// @ts-expect-error The WASM module reference is readonly.
corrupt.wasm = wasm;

// @ts-expect-error UnifiedPipeline is readonly.
pipeline.push({ type: "invert" });

// @ts-expect-error Pipeline input must be Uint8Array.
corrupt.runPipeline("invalid", pipeline);
