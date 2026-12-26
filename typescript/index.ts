import createCorruptModule from "../build-wasm/corrupt.mjs";

import { normalizePipeline } from "./defaults.js";

import type { PipelineResult, UnifiedPipeline } from "./types.js";

import type { WasmModule, WasmModuleOptions } from "./wasm.js";

export interface Corrupt {
  runPipeline(bytes: Uint8Array, pipeline: UnifiedPipeline): PipelineResult;

  readonly wasm: WasmModule;
}

export async function createCorrupt(
  options?: WasmModuleOptions,
): Promise<Corrupt> {
  const wasm = await createCorruptModule(options);

  return {
    wasm,
    runPipeline(bytes: Uint8Array, pipeline: UnifiedPipeline): PipelineResult {
      return wasm.runPipeline(bytes, normalizePipeline(pipeline));
    },
  };
}

export type * from "./types.js";

export type {
  WasmModule,
  WasmModuleOptions,
  WasmImage,
  WasmEncodedImage,
  WasmPipeline,
  WasmPipelineStep,
} from "./wasm.js";

export {
  DEFAULT_SEED,
  EFFECT_DEFAULTS,
  ENCODING_DEFAULTS,
  normalizeStep,
  normalizePipeline,
} from "./defaults.js";

