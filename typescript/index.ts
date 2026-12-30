import createCorruptModule from "../build-wasm/corrupt.mjs";

import { normalizePipeline } from "./defaults.js";

import type { PipelineResult, UnifiedPipeline } from "./types.js";

import type { WasmModule, WasmModuleOptions } from "./wasm.js";

export interface CorruptOptions extends WasmModuleOptions {
  wasmUrl?: string | URL;
}

export interface Corrupt {
  runPipeline(bytes: Uint8Array, pipeline: UnifiedPipeline): PipelineResult;

  readonly wasm: WasmModule;
}

export async function createCorrupt(
  options: CorruptOptions = {},
): Promise<Corrupt> {
  const { wasmUrl, ...wasmOptions } = options;

  if (wasmUrl !== undefined) {
    const originalLocateFile = wasmOptions.locateFile;

    wasmOptions.locateFile = (path, prefix) => {
      if (path === "corrupt.wasm") {
        return wasmUrl.toString();
      }
      return originalLocateFile?.(path, prefix) ?? prefix + path;
    };
  }

  const wasm = await createCorruptModule(wasmOptions);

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
  WasmDitherAlgorithm,
  WasmDitherAlgorithmEnum,
} from "./wasm.js";

export {
  DEFAULT_SEED,
  EFFECT_DEFAULTS,
  ENCODING_DEFAULTS,
  normalizeStep,
  normalizePipeline,
} from "./defaults.js";
