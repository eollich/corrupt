# CORRUPT

An experimental data corruption and manipulation toolkit written in C++20, initially focused on images.

CORRUPT provides deterministic, composable operations across decoded pixel data and encoded binary representations. It explores the intersection of low-level data manipulation, computational art, and digital experimentation.

The engine is available through a native C++ library, a command-line interface, and a WebAssembly-powered TypeScript API.

## Features

- PNG and JPEG decoding and encoding.
- Decoded pixel manipulation.
- Ordered Bayer, Floyd–Steinberg, and Atkinson dithering.
- Encoded binary corruption.
- JPEG structure-aware corruption.
- Composable pipelines across encoded and decoded representations.
- Deterministic, seed-based randomization.
- Native C++ and command-line interfaces.
- WebAssembly bindings with a typed JavaScript API.
- Browser, Web Worker, and Node.js support.
- No frontend framework dependencies.

## Effects

### Decoded

Operations performed directly on RGBA pixel data.

| Effect     | Description                                                        |
| ---------- | ------------------------------------------------------------------ |
| Invert     | Invert RGB channel values.                                         |
| Flip Bits  | Randomly flip individual pixel bits.                               |
| Shift R/B  | Spatially displace red and blue channels.                          |
| Scanlines  | Displace horizontal or vertical pixel bands.                       |
| Pixel Sort | Sort pixel segments by luminance.                                  |
| Dither     | Reduce color precision using ordered or error diffusion dithering. |

#### Dithering

Three dithering algorithms are supported:

| Algorithm       | Description                                                              | Auxiliary Space |
| --------------- | ------------------------------------------------------------------------ | --------------- |
| Ordered Bayer   | Apply a repeating threshold matrix to produce structured patterns.       | O(1)            |
| Floyd–Steinberg | Distribute quantization error across neighboring pixels.                 | O(W)            |
| Atkinson        | Distribute a fraction of quantization error across a wider neighborhood. | O(W)            |

All three algorithms operate in O(W × H) time, where W and H are the image width and height.

Dithering supports configurable quantization levels from 2 to 256, monochrome and independent RGB channel processing, and Bayer matrix sizes of 2×2, 4×4, and 8×8.

Monochrome processing uses Rec. 709 luminance coefficients. RGB processing quantizes each color channel independently.

All algorithms preserve image dimensions and alpha channel values. Dithering is deterministic and does not require a random seed.

### Encoded

Operations performed directly on binary image data.

| Effect            | Description                            |
| ----------------- | -------------------------------------- |
| Flip Encoded Bits | Randomly flip individual encoded bits. |
| Replace Bytes     | Replace randomly selected bytes.       |
| Swap Blocks       | Exchange non-overlapping byte blocks.  |
| Duplicate Blocks  | Duplicate selected byte blocks.        |
| Delete Blocks     | Remove selected byte blocks.           |

### JPEG

Format-aware operations that manipulate JPEG scan data while preserving structural markers.

| Effect             | Description                               |
| ------------------ | ----------------------------------------- |
| Flip JPEG Bits     | Randomly flip bits within JPEG scan data. |
| Replace JPEG Bytes | Replace bytes within JPEG scan data.      |

Encoded corruption may produce partially decodable or entirely undecodable images. This behavior is an intentional part of the toolkit.

## Native Build

### Requirements

- CMake 3.16 or later.
- A C++20-compatible compiler.

```sh
cmake -S . -B build
cmake --build build --parallel
```

### CLI

```sh
./build/corrupt
```

#### Dithering

Apply ordered Bayer dithering:

```sh
./build/corrupt input.png output.png dither \
  --algorithm ordered \
  --levels 2 \
  --monochrome true \
  --matrix-size 4
```

Apply Floyd–Steinberg dithering independently to each RGB channel:

```sh
./build/corrupt input.png output.png dither \
  --algorithm floyd-steinberg \
  --levels 4 \
  --monochrome false
```

Apply Atkinson dithering:

```sh
./build/corrupt input.png output.png dither \
  --algorithm atkinson
```

| Option          | Default   | Accepted Values                          |
| --------------- | --------- | ---------------------------------------- |
| `--algorithm`   | `ordered` | `ordered`, `floyd-steinberg`, `atkinson` |
| `--levels`      | `2`       | Integers from 2 to 256                   |
| `--monochrome`  | `true`    | `true`, `false`                          |
| `--matrix-size` | `4`       | `2`, `4`, `8`                            |

Matrix size applies only to ordered Bayer dithering and is ignored by error diffusion algorithms.

### Tests

```sh
ctest --test-dir build --output-on-failure
```

## WebAssembly Build

### Requirements

- Emscripten SDK.
- Node.js 24 LTS.
- npm.

```sh
npm install
npm run build
```

The distributable JavaScript, TypeScript declarations, and WebAssembly binary are generated in `dist/`.

### Package

Generate an installable npm package:

```sh
npm pack
```

Install the generated package into another project:

```sh
npm install /path/to/corrupt-0.1.0.tgz
```

## JavaScript / TypeScript

```ts
import { createCorrupt } from "corrupt";

const corrupt = await createCorrupt();

const result = corrupt.runPipeline(bytes, [
  { type: "decode" },
  { type: "shift-rb", offset: 20 },
  {
    type: "scanlines",
    probability: 0.25,
    maxOffset: 100,
    thickness: 10,
    direction: "horizontal",
    seed: 58,
  },
  { type: "encode", format: "png" },
]);
```

Pipeline input is provided as a `Uint8Array`. Results contain either decoded RGBA pixels or encoded binary data, depending on the final pipeline representation.

WebAssembly initialization is asynchronous. Pipeline execution is synchronous after initialization and can be performed inside a Web Worker.

Depending on the bundler, an explicit WebAssembly asset URL may be required.

### Dithering

Dithering is available as a decoded pipeline effect.

```ts
const result = corrupt.runPipeline(bytes, [
  { type: "decode" },
  {
    type: "dither",
    algorithm: "floyd-steinberg",
    levels: 4,
    monochrome: false,
  },
  { type: "encode", format: "png" },
]);
```

All dithering parameters are optional.

```ts
import type { DitherEffect } from "corrupt";

const effect: DitherEffect = {
  type: "dither",
  algorithm: "ordered",
  levels: 2,
  monochrome: true,
  matrixSize: 4,
};
```

| Parameter    | Type              | Default     | Accepted Values                                |
| ------------ | ----------------- | ----------- | ---------------------------------------------- |
| `algorithm`  | `DitherAlgorithm` | `"ordered"` | `"ordered"`, `"floyd-steinberg"`, `"atkinson"` |
| `levels`     | `number`          | `2`         | Integers from 2 to 256                         |
| `monochrome` | `boolean`         | `true`      | `true`, `false`                                |
| `matrixSize` | `number`          | `4`         | `2`, `4`, `8` for ordered dithering            |

Matrix size is ignored by Floyd–Steinberg and Atkinson dithering.

Dithering can be composed with other decoded effects and representation transitions.

```ts
const result = corrupt.runPipeline(bytes, [
  { type: "decode" },
  { type: "shift-rb", offset: 20 },
  {
    type: "dither",
    algorithm: "atkinson",
    levels: 4,
    monochrome: false,
  },
  { type: "encode", format: "png" },
]);
```

## Pipelines

Pipelines are ordered sequences of effects and representation transitions.

Every WebAssembly pipeline begins with encoded input bytes. Decode and encode operations explicitly transition between binary and pixel representations.

```text
Encoded Input
    |
    v
  Decode
    |
    v
Pixel Effects
    |
    v
 Encode JPEG
    |
    v
Encoded Effects
    |
    v
Encoded Output
```

Effects are executed sequentially. Each effect operates on the output of the preceding step.

Randomized effects support explicit seeds for reproducible results. Non-randomized effects, including dithering, produce deterministic output without requiring a seed.

## Testing

CORRUPT includes native, WebAssembly, package integration, and cross-browser tests.

```sh
# Native
ctest --test-dir build --output-on-failure

# WebAssembly
npm test

# TypeScript
npm run typecheck

# Package integration
npm run test:package

# Browser integration
npx playwright install
npm run test:browser
```

Run the complete WebAssembly, package integration, and browser test suites:

```sh
npm run test:all
```

Browser integration tests cover Chromium, Firefox, and WebKit.

## Architecture

```text
Application
    |
TypeScript API
    |
WebAssembly / Emscripten
    |
C++20 Core
```

The core engine is independent of JavaScript, WebAssembly, and any frontend framework. Native and WebAssembly consumers share the same underlying implementation.

## Status

Version 0.1.0 — initial release.

Version 0.2.0 is currently in development, expanding the toolkit with additional computational image processing and rendering effects.

- [x] Ordered Bayer dithering.
- [x] Floyd–Steinberg dithering.
- [x] Atkinson dithering.
- [ ] ASCII rendering.
