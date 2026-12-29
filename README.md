# CORRUPT

An experimental data corruption and manipulation toolkit written in C++20, initially focused on images.

CORRUPT provides deterministic, composable operations across decoded pixel data and encoded binary representations. It explores the intersection of low-level data manipulation, computational art, and digital experimentation.

The engine is available through a native C++ library, a command-line interface, and a WebAssembly-powered TypeScript API.

## Features

- PNG and JPEG decoding and encoding.
- Decoded pixel manipulation.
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

| Effect | Description |
| --- | --- |
| Invert | Invert RGB channel values. |
| Flip Bits | Randomly flip individual pixel bits. |
| Shift R/B | Spatially displace red and blue channels. |
| Scanlines | Displace horizontal or vertical pixel bands. |
| Pixel Sort | Sort pixel segments by luminance. |

### Encoded

Operations performed directly on binary image data.

| Effect | Description |
| --- | --- |
| Flip Encoded Bits | Randomly flip individual encoded bits. |
| Replace Bytes | Replace randomly selected bytes. |
| Swap Blocks | Exchange non-overlapping byte blocks. |
| Duplicate Blocks | Duplicate selected byte blocks. |
| Delete Blocks | Remove selected byte blocks. |

### JPEG

Format-aware operations that manipulate JPEG scan data while preserving structural markers.

| Effect | Description |
| --- | --- |
| Flip JPEG Bits | Randomly flip bits within JPEG scan data. |
| Replace JPEG Bytes | Replace bytes within JPEG scan data. |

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

Randomized effects support explicit seeds for reproducible results.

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

Version 0.1.0 — initial implementation complete.

The core engine, native CLI, WebAssembly bindings, TypeScript API, and package infrastructure are implemented.

The project is undergoing release preparation, documentation, and integration refinement.
