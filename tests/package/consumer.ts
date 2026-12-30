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
  DecodedEffect,
  DitherAlgorithm,
  DitherEffect,
  WasmDitherAlgorithm,
  WasmDitherAlgorithmEnum,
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

// Dithering public type declarations

const ditherAlgorithm: DitherAlgorithm = "ordered";

const ditherAlgorithms: readonly DitherAlgorithm[] = [
  "ordered",
  "floyd-steinberg",
  "atkinson",
];

const defaultDitherEffect: DitherEffect = {
  type: "dither",
};

const configuredDitherEffect: DitherEffect = {
  type: "dither",
  algorithm: ditherAlgorithm,
  levels: 4,
  monochrome: false,
  matrixSize: 8,
};

const partialDitherEffect: DitherEffect = {
  type: "dither",
  algorithm: "atkinson",
};

const decodedDitherEffect: DecodedEffect = configuredDitherEffect;

const ditherStep: PipelineStep = configuredDitherEffect;

const ditherPipeline: UnifiedPipeline = [
  { type: "decode" },
  defaultDitherEffect,
  configuredDitherEffect,
  partialDitherEffect,
  { type: "invert" },
  { type: "encode", format: "png" },
];

// Public dithering defaults

const defaultDitherAlgorithm: DitherAlgorithm =
  EFFECT_DEFAULTS.dither.algorithm;

const defaultDitherLevels: number = EFFECT_DEFAULTS.dither.levels;

const defaultDitherMonochrome: boolean = EFFECT_DEFAULTS.dither.monochrome;

const defaultDitherMatrixSize: number = EFFECT_DEFAULTS.dither.matrixSize;

// Normalized dithering types

const normalizedDitherStep: WasmPipelineStep = normalizeStep(
  configuredDitherEffect,
);

const normalizedDitherPipeline: WasmPipeline =
  normalizePipeline(ditherPipeline);

type NormalizedDitherEffect = Extract<WasmPipelineStep, { type: "dither" }>;

const completeWasmDitherStep: NormalizedDitherEffect = {
  type: "dither",
  algorithm: "floyd-steinberg",
  levels: 4,
  monochrome: false,
  matrixSize: 8,
};

if (normalizedDitherStep.type === "dither") {
  const algorithm: DitherAlgorithm = normalizedDitherStep.algorithm;
  const levels: number = normalizedDitherStep.levels;
  const monochrome: boolean = normalizedDitherStep.monochrome;
  const matrixSize: number = normalizedDitherStep.matrixSize;
}

// Direct WASM dithering types

const wasmDitherAlgorithms: WasmDitherAlgorithmEnum = wasm.DitherAlgorithm;

const orderedAlgorithm: WasmDitherAlgorithm = wasmDitherAlgorithms.Ordered;

const floydSteinbergAlgorithm: WasmDitherAlgorithm =
  wasmDitherAlgorithms.FloydSteinberg;

const atkinsonAlgorithm: WasmDitherAlgorithm = wasmDitherAlgorithms.Atkinson;

const orderedAlgorithmValue: number = orderedAlgorithm.value;

const ditherImage: WasmImage = wasm.Image.create(
  1,
  1,
  new Uint8Array([128, 128, 128, 255]),
);

wasm.dither(ditherImage, orderedAlgorithm, 2, true, 4);

wasm.dither(ditherImage, floydSteinbergAlgorithm, 4, false, 4);

wasm.dither(ditherImage, atkinsonAlgorithm, 4, true, 8);

const ditherPixels: Uint8Array = ditherImage.data();

ditherImage.delete();

const ditherResult: PipelineResult = corrupt.runPipeline(input, ditherPipeline);

const directDitherResult: PipelineResult = wasm.runPipeline(
  input,
  normalizedDitherPipeline,
);

// Invalid public dithering types

// @ts-expect-error Unknown dithering algorithm.
const invalidDitherAlgorithm: DitherAlgorithm = "unknown";

const invalidDitherAlgorithmStep: DitherEffect = {
  type: "dither",
  // @ts-expect-error Algorithm must be a supported string literal.
  algorithm: "FloydSteinberg",
};

const invalidDitherLevels: DitherEffect = {
  type: "dither",
  // @ts-expect-error Levels must be a number.
  levels: "4",
};

const invalidDitherMonochrome: DitherEffect = {
  type: "dither",
  // @ts-expect-error Monochrome must be a boolean.
  monochrome: "false",
};

const invalidDitherMatrixSize: DitherEffect = {
  type: "dither",
  // @ts-expect-error Matrix size must be a number.
  matrixSize: "4",
};

// Invalid normalized dithering types

// @ts-expect-error Normalized dithering requires all parameters.
const incompleteWasmDitherStep: NormalizedDitherEffect = {
  type: "dither",
  algorithm: "ordered",
};

// Invalid direct WASM dithering types

// @ts-expect-error Direct binding requires a WASM enum, not a string.
wasm.dither(ditherImage, "ordered", 2, true, 4);

// @ts-expect-error Direct binding requires a WASM enum, not a number.
wasm.dither(ditherImage, 0, 2, true, 4);

// @ts-expect-error Levels must be a number.
wasm.dither(ditherImage, orderedAlgorithm, "2", true, 4);

// @ts-expect-error Monochrome must be a boolean.
wasm.dither(ditherImage, orderedAlgorithm, 2, "true", 4);

// @ts-expect-error Matrix size must be a number.
wasm.dither(ditherImage, orderedAlgorithm, 2, true, "4");

// @ts-expect-error Direct binding requires all five arguments.
wasm.dither(ditherImage, orderedAlgorithm, 2, true);

// @ts-expect-error WASM enum values are readonly.
orderedAlgorithm.value = 123;

// @ts-expect-error WASM enum members are readonly.
wasmDitherAlgorithms.Ordered = atkinsonAlgorithm;

// @ts-expect-error WASM enum reference is readonly.
wasm.DitherAlgorithm = wasmDitherAlgorithms;
