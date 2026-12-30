import type { ByteRange, PipelineStep, PipelineResult } from "./types.js";

export interface WasmObject {
  delete(): void;
}

export interface WasmImage extends WasmObject {
  width(): number;
  height(): number;
  data(): Uint8Array;

  savePng(path: string): void;

  encodePng(): WasmEncodedImage;
  encodeJpeg(quality: number): WasmEncodedImage;
}

export interface WasmEncodedImage extends WasmObject {
  data(): Uint8Array;

  save(path: string): void;
  decode(): WasmImage;
}

export interface WasmImageClass {
  load(path: string): WasmImage;

  create(width: number, height: number, bytes: Uint8Array): WasmImage;
}

export interface WasmEncodedImageClass {
  load(path: string): WasmEncodedImage;
  create(bytes: Uint8Array): WasmEncodedImage;
}

export interface WasmScanlineDirection {
  readonly value: number;
}

export interface WasmScanlineDirectionEnum {
  readonly Horizontal: WasmScanlineDirection;
  readonly Vertical: WasmScanlineDirection;
  readonly Both: WasmScanlineDirection;
}

export interface WasmDitherAlgorithm {
  readonly value: number;
}

export interface WasmDitherAlgorithmEnum {
  readonly Ordered: WasmDitherAlgorithm;
  readonly FloydSteinberg: WasmDitherAlgorithm;
  readonly Atkinson: WasmDitherAlgorithm;
}

type NormalizeStep<T> = T extends PipelineStep
  ? Required<Omit<T, "range" | "quality">> &
      Pick<T, Extract<keyof T, "range" | "quality">>
  : never;

export type WasmPipelineStep = NormalizeStep<PipelineStep>;

export type WasmPipeline = readonly WasmPipelineStep[];

export interface WasmFileSystem {
  writeFile(path: string, data: Uint8Array): void;

  readFile(path: string): Uint8Array;

  unlink(path: string): void;
}

export interface WasmModule {
  readonly Image: WasmImageClass;
  readonly EncodedImage: WasmEncodedImageClass;
  readonly ScanlineDirection: WasmScanlineDirectionEnum;
  readonly DitherAlgorithm: WasmDitherAlgorithmEnum;
  readonly FS: WasmFileSystem;

  //decoded effects

  invert(image: WasmImage): void;

  flipBits(image: WasmImage, probability: number, seed: number): void;

  shiftRBChannels(image: WasmImage, offset: number): void;

  shiftScanlines(
    image: WasmImage,
    probability: number,
    maxOffset: number,
    thickness: number,
    seed: number,
    direction: WasmScanlineDirection,
  ): void;

  sortPixels(
    image: WasmImage,
    minLuma: number,
    maxLuma: number,
    ascending: boolean,
    direction: WasmScanlineDirection,
  ): void;

  dither(
    image: WasmImage,
    algorithm: WasmDitherAlgorithm,
    levels: number,
    monochrome: boolean,
    matrixSize: number,
  ): void;

  //encoded effects

  flipEncodedBits(
    image: WasmEncodedImage,
    probability: number,
    seed: number,
    range: ByteRange | null | undefined,
  ): void;

  replaceBytes(
    image: WasmEncodedImage,
    probability: number,
    seed: number,
    range: ByteRange | null | undefined,
  ): void;

  swapBlocks(
    image: WasmEncodedImage,
    blockSize: number,
    count: number,
    seed: number,
    range: ByteRange | null | undefined,
  ): void;

  duplicateBlocks(
    image: WasmEncodedImage,
    blockSize: number,
    count: number,
    seed: number,
    range: ByteRange | null | undefined,
  ): void;

  deleteBlocks(
    image: WasmEncodedImage,
    blockSize: number,
    count: number,
    seed: number,
    range: ByteRange | null | undefined,
  ): void;

  // jpeg aware effects

  flipJpegBits(
    image: WasmEncodedImage,
    probability: number,
    seed: number,
  ): void;

  replaceJpegBytes(
    image: WasmEncodedImage,
    probability: number,
    seed: number,
  ): void;

  //unified pipeline

  runPipeline(bytes: Uint8Array, pipeline: WasmPipeline): PipelineResult;
}

export interface WasmModuleOptions {
  locateFile?: (path: string, prefix: string) => string;
  wasmBinary?: ArrayBuffer | Uint8Array;
}

export type WasmModuleFactory = (
  options?: WasmModuleOptions,
) => Promise<WasmModule>;
