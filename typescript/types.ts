export type ScanlineDirection = "horizontal" | "vertical" | "both";

export type DitherAlgorithm = "ordered" | "floyd-steinberg" | "atkinson";

export interface ByteRange {
  begin: number;
  end: number;
}

export interface InvertEffect {
  type: "invert";
}

export interface FlipBitsEffect {
  type: "flip-bits";
  probability?: number;
  seed?: number;
}

export interface ShiftRBEffect {
  type: "shift-rb";
  offset?: number;
}

export interface ScanlineEffect {
  type: "scanlines";
  probability?: number;
  maxOffset?: number;
  thickness?: number;
  seed?: number;
  direction?: ScanlineDirection;
}

export interface PixelSortEffect {
  type: "pixel-sort";
  minLuma?: number;
  maxLuma?: number;
  ascending?: boolean;
  direction?: ScanlineDirection;
}

export interface DitherEffect {
  type: "dither";
  algorithm?: DitherAlgorithm;
  levels?: number;
  monochrome?: boolean;
  matrixSize?: number;
}

export type DecodedEffect =
  | InvertEffect
  | FlipBitsEffect
  | ShiftRBEffect
  | ScanlineEffect
  | PixelSortEffect
  | DitherEffect;

export interface FlipEncodedBitsEffect {
  type: "flip-encoded-bits";
  probability?: number;
  seed?: number;
  range?: ByteRange;
}

export interface ReplaceBytesEffect {
  type: "replace-bytes";
  probability?: number;
  seed?: number;
  range?: ByteRange;
}

export interface SwapBlocksEffect {
  type: "swap-blocks";
  blockSize?: number;
  count?: number;
  seed?: number;
  range?: ByteRange;
}

export interface DuplicateBlocksEffect {
  type: "duplicate-blocks";
  blockSize?: number;
  count?: number;
  seed?: number;
  range?: ByteRange;
}

export interface DeleteBlocksEffect {
  type: "delete-blocks";
  blockSize?: number;
  count?: number;
  seed?: number;
  range?: ByteRange;
}

export interface FlipJpegBitsEffect {
  type: "flip-jpeg-bits";
  probability?: number;
  seed?: number;
}

export interface ReplaceJpegBytesEffect {
  type: "replace-jpeg-bytes";
  probability?: number;
  seed?: number;
}

export type EncodedEffect =
  | FlipEncodedBitsEffect
  | ReplaceBytesEffect
  | SwapBlocksEffect
  | DuplicateBlocksEffect
  | DeleteBlocksEffect
  | FlipJpegBitsEffect
  | ReplaceJpegBytesEffect;

export interface DecodeStep {
  type: "decode";
}

export interface PngEncodeStep {
  type: "encode";
  format: "png";
}

export interface JpegEncodeStep {
  type: "encode";
  format: "jpeg";
  quality?: number;
}

export type EncodeStep = PngEncodeStep | JpegEncodeStep;

export type PipelineStep =
  | DecodedEffect
  | EncodedEffect
  | DecodeStep
  | EncodeStep;

export type UnifiedPipeline = readonly PipelineStep[];

export interface DecodedResult {
  type: "decoded";
  width: number;
  height: number;
  data: Uint8Array;
}

export interface EncodedResult {
  type: "encoded";
  data: Uint8Array;
}

export type PipelineResult = DecodedResult | EncodedResult;
