import type { PipelineStep, UnifiedPipeline } from "./types.js";
import type { WasmPipelineStep, WasmPipeline } from "./wasm.js";

export const DEFAULT_SEED = 58;

export const EFFECT_DEFAULTS = {
  "flip-bits": {
    probability: 0.02,
    seed: DEFAULT_SEED,
  },
  "shift-rb": {
    offset: 20,
  },
  scanlines: {
    probability: 0.25,
    maxOffset: 100,
    thickness: 10,
    seed: DEFAULT_SEED,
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
    seed: DEFAULT_SEED,
  },
  "replace-bytes": {
    probability: 0.001,
    seed: DEFAULT_SEED,
  },
  "swap-blocks": {
    blockSize: 16,
    count: 1,
    seed: DEFAULT_SEED,
  },
  "duplicate-blocks": {
    blockSize: 16,
    count: 1,
    seed: DEFAULT_SEED,
  },
  "delete-blocks": {
    blockSize: 16,
    count: 1,
    seed: DEFAULT_SEED,
  },
  "flip-jpeg-bits": {
    probability: 0.0001,
    seed: DEFAULT_SEED,
  },
  "replace-jpeg-bytes": {
    probability: 0.001,
    seed: DEFAULT_SEED,
  },
} as const;

export const ENCODING_DEFAULTS = {
  jpeg: {
    quality: 90,
  },
} as const;

export function normalizeStep(step: PipelineStep): WasmPipelineStep {
  switch (step.type) {
    case "decode":
    case "invert":
      return { ...step };

    case "encode":
      if (step.format === "png") {
        return { ...step };
      }

      return {
        ...step,
        quality: step.quality ?? ENCODING_DEFAULTS.jpeg.quality,
      };

    case "flip-bits":
      return {
        ...step,
        probability:
          step.probability ?? EFFECT_DEFAULTS["flip-bits"].probability,
        seed: step.seed ?? EFFECT_DEFAULTS["flip-bits"].seed,
      };

    case "shift-rb":
      return {
        ...step,
        offset: step.offset ?? EFFECT_DEFAULTS["shift-rb"].offset,
      };

    case "scanlines":
      return {
        ...step,
        probability: step.probability ?? EFFECT_DEFAULTS.scanlines.probability,
        maxOffset: step.maxOffset ?? EFFECT_DEFAULTS.scanlines.maxOffset,
        thickness: step.thickness ?? EFFECT_DEFAULTS.scanlines.thickness,
        seed: step.seed ?? EFFECT_DEFAULTS.scanlines.seed,
        direction: step.direction ?? EFFECT_DEFAULTS.scanlines.direction,
      };

    case "pixel-sort":
      return {
        ...step,
        minLuma: step.minLuma ?? EFFECT_DEFAULTS["pixel-sort"].minLuma,
        maxLuma: step.maxLuma ?? EFFECT_DEFAULTS["pixel-sort"].maxLuma,
        ascending: step.ascending ?? EFFECT_DEFAULTS["pixel-sort"].ascending,
        direction: step.direction ?? EFFECT_DEFAULTS["pixel-sort"].direction,
      };

    case "dither":
      return {
        type: step.type,
        algorithm: step.algorithm ?? EFFECT_DEFAULTS.dither.algorithm,
        levels: step.levels ?? EFFECT_DEFAULTS.dither.levels,
        monochrome: step.monochrome ?? EFFECT_DEFAULTS.dither.monochrome,
        matrixSize: step.matrixSize ?? EFFECT_DEFAULTS.dither.matrixSize,
      };

    case "flip-encoded-bits":
    case "replace-bytes":
    case "flip-jpeg-bits":
    case "replace-jpeg-bytes": {
      const defaults = EFFECT_DEFAULTS[step.type];

      return {
        ...step,
        probability: step.probability ?? defaults.probability,
        seed: step.seed ?? defaults.seed,
      };
    }
    case "swap-blocks":
    case "duplicate-blocks":
    case "delete-blocks": {
      const defaults = EFFECT_DEFAULTS[step.type];

      return {
        ...step,
        blockSize: step.blockSize ?? defaults.blockSize,
        count: step.count ?? defaults.count,
        seed: step.seed ?? defaults.seed,
      };
    }
    default: {
      const exhaustive: never = step;

      throw new Error(`Unknown pipeline step: ${JSON.stringify(exhaustive)}`);
    }
  }
}

export function normalizePipeline(pipeline: UnifiedPipeline): WasmPipeline {
  return pipeline.map(normalizeStep);
}
