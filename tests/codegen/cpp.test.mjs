import assert from "node:assert/strict";
import { test } from "node:test";

import { loadSchema } from "../../scripts/codegen/schema.mjs";

import { generateCpp } from "../../scripts/codegen/cpp.mjs";

import { GENERATED_HEADER } from "../../scripts/codegen/files.mjs";

const schema = loadSchema();

function createSchema() {
  return structuredClone(schema);
}

function getEffect(schema, name) {
  const effect = schema.effects.find((effect) => effect.name === name);

  assert.ok(effect, `Missing effect: ${name}`);

  return effect;
}

function getParameter(schema, effectName, parameterName) {
  const parameter = getEffect(schema, effectName).parameters.find(
    (parameter) => parameter.name === parameterName,
  );

  assert.ok(parameter, `Missing parameter: ${parameterName}`);

  return parameter;
}

function getFile(files, filename) {
  const content = files.get(`include/generated/${filename}`);

  assert.equal(typeof content, "string", `Missing generated file: ${filename}`);

  return content;
}

// General generation

test("generates the required native declaration files", () => {
  const files = generateCpp(schema);

  for (const filename of [
    "effect_enums.h",
    "decoded_functions.inc",
    "encoded_functions.inc",
    "jpeg_functions.inc",
    "decoded_configs.inc",
    "encoded_configs.inc",
  ]) {
    getFile(files, filename);
  }
});

test("generates deterministic C++ output", () => {
  assert.deepEqual(generateCpp(schema), generateCpp(schema));
});

test("does not modify the input schema", () => {
  const input = createSchema();
  const original = structuredClone(input);

  generateCpp(input);

  assert.deepEqual(input, original);
});

test("adds generated source headers", () => {
  for (const content of generateCpp(schema).values()) {
    assert.ok(content.startsWith(`${GENERATED_HEADER}\n`));
  }
});

test("generated files end with a newline", () => {
  for (const content of generateCpp(schema).values()) {
    assert.ok(content.endsWith("\n"));
  }
});

// Enum generation

test("generates the scanline direction enum", () => {
  const content = getFile(generateCpp(schema), "effect_enums.h");

  assert.ok(
    content.includes(
      [
        "enum class ScanlineDirection {",
        "  Horizontal,",
        "  Vertical,",
        "  Both",
        "};",
      ].join("\n"),
    ),
  );
});

test("generates the dithering algorithm enum", () => {
  const content = getFile(generateCpp(schema), "effect_enums.h");

  assert.ok(
    content.includes(
      [
        "enum class DitherAlgorithm {",
        "  Ordered,",
        "  FloydSteinberg,",
        "  Atkinson",
        "};",
      ].join("\n"),
    ),
  );
});

test("generates a standalone enum header", () => {
  const content = getFile(generateCpp(schema), "effect_enums.h");

  assert.match(content, /#pragma once/);
  assert.match(content, /namespace corrupt \{/);
});

test("generates newly added enum members", () => {
  const input = createSchema();

  input.enums.ScanlineDirection.values.diagonal = "Diagonal";

  const content = getFile(generateCpp(input), "effect_enums.h");

  assert.match(content, /Both,\n  Diagonal/);
});

// Function declarations

test("generates functions without effect parameters", () => {
  const content = getFile(generateCpp(schema), "decoded_functions.inc");

  assert.match(content, /void invert\(Image &image\);/);
});

test("generates decoded function declarations", () => {
  const content = getFile(generateCpp(schema), "decoded_functions.inc");

  for (const effect of schema.effects.filter(
    (effect) => effect.representation === "decoded",
  )) {
    assert.ok(content.includes(`void ${effect.function}(`));
  }
});

test("generates raw encoded function declarations", () => {
  const content = getFile(generateCpp(schema), "encoded_functions.inc");

  for (const effect of schema.effects.filter(
    (effect) => effect.category === "raw",
  )) {
    assert.ok(content.includes(`void ${effect.function}(`));
  }
});

test("generates JPEG function declarations separately", () => {
  const files = generateCpp(schema);

  const jpeg = getFile(files, "jpeg_functions.inc");

  const raw = getFile(files, "encoded_functions.inc");

  for (const effect of schema.effects.filter(
    (effect) => effect.category === "jpeg",
  )) {
    assert.ok(jpeg.includes(`void ${effect.function}(`));

    assert.ok(!raw.includes(`void ${effect.function}(`));
  }
});

test("uses the correct decoded image type", () => {
  const content = getFile(generateCpp(schema), "decoded_functions.inc");

  assert.match(content, /Image &image/);
  assert.doesNotMatch(content, /EncodedImage &image/);
});

test("uses the correct encoded image type", () => {
  const files = generateCpp(schema);

  for (const filename of ["encoded_functions.inc", "jpeg_functions.inc"]) {
    assert.match(getFile(files, filename), /EncodedImage &image/);
  }
});

test("preserves native function argument ordering", () => {
  const content = getFile(generateCpp(schema), "decoded_functions.inc");

  assert.match(
    content,
    /void shift_scanlines\(\s*Image &image,\s*double probability,\s*int max_offset,\s*int thickness,\s*std::uint32_t seed,\s*ScanlineDirection direction\s*\);/,
  );
});

test("preserves the native dither matrix default", () => {
  const content = getFile(generateCpp(schema), "decoded_functions.inc");

  assert.match(content, /int matrix_size = 4/);
});

test("does not introduce CLI defaults into native functions", () => {
  const content = getFile(generateCpp(schema), "decoded_functions.inc");

  assert.match(
    content,
    /void flip_bits\(Image &image, double probability, std::uint32_t seed\);/,
  );
});

test("preserves optional encoded range arguments", () => {
  const content = getFile(generateCpp(schema), "encoded_functions.inc");

  assert.match(content, /std::optional<ByteRange> range = std::nullopt/);
});

// Configuration structs

test("generates empty configuration structs", () => {
  const content = getFile(generateCpp(schema), "decoded_configs.inc");

  assert.match(content, /struct InvertEffect \{\};/);
});

test("generates every effect configuration", () => {
  const files = generateCpp(schema);

  for (const effect of schema.effects) {
    const filename =
      effect.representation === "decoded"
        ? "decoded_configs.inc"
        : "encoded_configs.inc";

    const content = getFile(files, filename);

    assert.ok(content.includes(`struct ${effect.config} {`));
  }
});

test("preserves configuration member ordering", () => {
  const content = getFile(generateCpp(schema), "decoded_configs.inc");

  assert.ok(
    content.includes(
      [
        "struct ScanlineEffect {",
        "  double probability;",
        "  int max_offset;",
        "  int thickness;",
        "  std::uint32_t seed;",
        "  ScanlineDirection direction;",
        "};",
      ].join("\n"),
    ),
  );
});

test("preserves configurations without native defaults", () => {
  const content = getFile(generateCpp(schema), "decoded_configs.inc");

  assert.ok(
    content.includes(
      [
        "struct FlipBitsEffect {",
        "  double probability;",
        "  std::uint32_t seed;",
        "};",
      ].join("\n"),
    ),
  );
});

test("preserves native dither configuration defaults", () => {
  const content = getFile(generateCpp(schema), "decoded_configs.inc");

  assert.ok(
    content.includes(
      [
        "struct DitherEffect {",
        "  DitherAlgorithm algorithm = DitherAlgorithm::Ordered;",
        "  int levels = 2;",
        "  bool monochrome = true;",
        "  int matrix_size = 4;",
        "};",
      ].join("\n"),
    ),
  );
});

test("preserves optional encoded configuration members", () => {
  const content = getFile(generateCpp(schema), "encoded_configs.inc");

  assert.ok(
    content.includes(
      [
        "struct SwapBlocksEffect {",
        "  std::size_t block_size;",
        "  std::size_t count;",
        "  std::uint32_t seed;",
        "  std::optional<ByteRange> range = std::nullopt;",
        "};",
      ].join("\n"),
    ),
  );
});

test("generates JPEG configurations in the encoded pipeline", () => {
  const content = getFile(generateCpp(schema), "encoded_configs.inc");

  assert.match(content, /struct FlipJpegBitsEffect/);
  assert.match(content, /struct ReplaceJpegBytesEffect/);
});

// Default expression generation

test("generates native enum default expressions", () => {
  const input = createSchema();

  getParameter(input, "dither", "algorithm").default = "atkinson";

  const content = getFile(generateCpp(input), "decoded_configs.inc");

  assert.match(
    content,
    /DitherAlgorithm algorithm = DitherAlgorithm::Atkinson;/,
  );
});

test("generates false native boolean defaults", () => {
  const input = createSchema();

  getParameter(input, "dither", "monochrome").default = false;

  const content = getFile(generateCpp(input), "decoded_configs.inc");

  assert.match(content, /bool monochrome = false;/);
});

test("resolves constants for native defaults", () => {
  const input = createSchema();

  getParameter(input, "flip-bits", "seed").nativeDefault = true;

  const content = getFile(generateCpp(input), "decoded_configs.inc");

  assert.match(content, /std::uint32_t seed = 58;/);
});

test("reflects changes to constant definitions", () => {
  const input = createSchema();

  input.constants.DEFAULT_SEED = 123;

  getParameter(input, "flip-bits", "seed").nativeDefault = true;

  const content = getFile(generateCpp(input), "decoded_configs.inc");

  assert.match(content, /std::uint32_t seed = 123;/);
});

test("generates floating-point default expressions", () => {
  const input = createSchema();

  const parameter = getParameter(input, "flip-bits", "probability");

  parameter.nativeDefault = true;
  parameter.default = 0.25;

  const content = getFile(generateCpp(input), "decoded_configs.inc");

  assert.match(content, /double probability = 0\.25;/);
});

test("generates integer-valued floating-point defaults", () => {
  const input = createSchema();

  const parameter = getParameter(input, "flip-bits", "probability");

  parameter.nativeDefault = true;
  parameter.default = 1;

  const content = getFile(generateCpp(input), "decoded_configs.inc");

  assert.match(content, /double probability = 1\.0;/);
});

test("generates string defaults", () => {
  const input = createSchema();

  getEffect(input, "invert").parameters.push({
    name: "label",
    type: "string",
    description: "Example label.",
    default: "corrupt",
    nativeDefault: true,
  });

  const content = getFile(generateCpp(input), "decoded_configs.inc");

  assert.match(content, /std::string label = "corrupt";/);
});

test("reflects changes to native function defaults", () => {
  const input = createSchema();

  getParameter(input, "dither", "matrix_size").default = 8;

  const content = getFile(generateCpp(input), "decoded_functions.inc");

  assert.match(content, /int matrix_size = 8/);
});

// Extensibility

test("generates declarations for a newly added effect", () => {
  const input = createSchema();

  input.effects.push({
    name: "example",
    description: "Example decoded effect.",
    representation: "decoded",
    category: "decoded",
    config: "ExampleEffect",
    function: "example",
    binding: "example",
    parameters: [
      {
        name: "intensity",
        type: "number",
        description: "Effect intensity.",
        default: 0.5,
      },
    ],
  });

  input.manifest.effects.push("example");

  const files = generateCpp(input);

  assert.match(
    getFile(files, "decoded_functions.inc"),
    /void example\(Image &image, double intensity\);/,
  );

  assert.match(
    getFile(files, "decoded_configs.inc"),
    /struct ExampleEffect \{\s*double intensity;\s*\};/,
  );
});

// Variant generation

test("generates the decoded effect variant", () => {
  const content = getFile(generateCpp(schema), "decoded_variant.inc");

  assert.match(content, /using Effect = std::variant</);
});

test("generates the encoded effect variant", () => {
  const content = getFile(generateCpp(schema), "encoded_variant.inc");

  assert.match(content, /using EncodedEffect = std::variant</);
});

function getVariantAlternatives(content) {
  const match = content.match(/std::variant<([\s\S]*?)>;/);

  assert.ok(match, "Missing variant declaration");

  return match[1].split(",").map((alternative) => alternative.trim());
}

test("preserves decoded variant alternative ordering", () => {
  const content = getFile(generateCpp(schema), "decoded_variant.inc");

  const expected = schema.effects
    .filter((effect) => effect.representation === "decoded")
    .map((effect) => effect.config);

  assert.deepEqual(getVariantAlternatives(content), expected);
});

test("preserves encoded variant alternative ordering", () => {
  const content = getFile(generateCpp(schema), "encoded_variant.inc");

  const expected = schema.effects
    .filter((effect) => effect.representation === "encoded")
    .map((effect) => effect.config);

  assert.deepEqual(getVariantAlternatives(content), expected);
});

test("preserves the original decoded variant prefix", () => {
  const content = getFile(generateCpp(schema), "decoded_variant.inc");

  assert.deepEqual(getVariantAlternatives(content).slice(0, 6), [
    "InvertEffect",
    "FlipBitsEffect",
    "ShiftRBEffect",
    "ScanlineEffect",
    "PixelSortEffect",
    "DitherEffect",
  ]);
});

test("preserves the original encoded variant prefix", () => {
  const content = getFile(generateCpp(schema), "encoded_variant.inc");

  assert.deepEqual(getVariantAlternatives(content).slice(0, 7), [
    "FlipEncodedBitsEffect",
    "ReplaceBytesEffect",
    "SwapBlocksEffect",
    "DuplicateBlocksEffect",
    "DeleteBlocksEffect",
    "FlipJpegBitsEffect",
    "ReplaceJpegBytesEffect",
  ]);
});

test("does not include encoded effects in the decoded variant", () => {
  const content = getFile(generateCpp(schema), "decoded_variant.inc");

  const alternatives = getVariantAlternatives(content);

  for (const effect of schema.effects.filter(
    (effect) => effect.representation === "encoded",
  )) {
    assert.ok(!alternatives.includes(effect.config));
  }
});

test("does not include decoded effects in the encoded variant", () => {
  const content = getFile(generateCpp(schema), "encoded_variant.inc");

  const alternatives = getVariantAlternatives(content);

  for (const effect of schema.effects.filter(
    (effect) => effect.representation === "decoded",
  )) {
    assert.ok(!alternatives.includes(effect.config));
  }
});

// Dispatch generation

function getDispatch(files, representation) {
  const filename = `src/generated/${representation}_dispatch.inc`;

  const content = files.get(filename);

  assert.equal(typeof content, "string", `Missing generated file: ${filename}`);

  return content;
}

test("generates decoded dispatch", () => {
  const content = getDispatch(generateCpp(schema), "decoded");

  assert.match(content, /if constexpr \(std::is_same_v<T, InvertEffect>\)/);
});

test("generates encoded dispatch", () => {
  const content = getDispatch(generateCpp(schema), "encoded");

  assert.match(
    content,
    /if constexpr \(std::is_same_v<T, FlipEncodedBitsEffect>\)/,
  );
});

test("generates dispatch for parameterless effects", () => {
  const content = getDispatch(generateCpp(schema), "decoded");

  assert.match(
    content,
    /if constexpr \(std::is_same_v<T, InvertEffect>\) \{\s*invert\(image\);\s*\}/,
  );
});

test("generates decoded dispatch with parameters", () => {
  const content = getDispatch(generateCpp(schema), "decoded");

  assert.match(
    content,
    /flip_bits\(image, config\.probability, config\.seed\);/,
  );
});

test("preserves scanline argument ordering", () => {
  const content = getDispatch(generateCpp(schema), "decoded");

  assert.ok(
    content.includes(
      "shift_scanlines(image, config.probability, config.max_offset, config.thickness, config.seed, config.direction);",
    ),
  );
});

test("preserves pixel sort argument ordering", () => {
  const content = getDispatch(generateCpp(schema), "decoded");

  assert.ok(
    content.includes(
      "sort_pixels(image, config.min_luma, config.max_luma, config.ascending, config.direction);",
    ),
  );
});

test("passes native default parameters explicitly", () => {
  const content = getDispatch(generateCpp(schema), "decoded");

  assert.ok(
    content.includes(
      "dither(image, config.algorithm, config.levels, config.monochrome, config.matrix_size);",
    ),
  );
});

test("passes optional byte ranges through dispatch", () => {
  const content = getDispatch(generateCpp(schema), "encoded");

  assert.ok(
    content.includes(
      "swap_blocks(image, config.block_size, config.count, config.seed, config.range);",
    ),
  );
});

test("includes JPEG effects in encoded dispatch", () => {
  const content = getDispatch(generateCpp(schema), "encoded");

  assert.ok(
    content.includes("flip_jpeg_bits(image, config.probability, config.seed);"),
  );

  assert.ok(
    content.includes(
      "replace_jpeg_bytes(image, config.probability, config.seed);",
    ),
  );
});

for (const representation of ["decoded", "encoded"]) {
  test(`generates every ${representation} dispatch branch`, () => {
    const content = getDispatch(generateCpp(schema), representation);

    const effects = schema.effects.filter(
      (effect) => effect.representation === representation,
    );

    for (const effect of effects) {
      assert.ok(
        content.includes(`std::is_same_v<T, ${effect.config}>`),
        `Missing dispatch branch: ${effect.config}`,
      );
    }
  });

  test(`generates every ${representation} function invocation`, () => {
    const content = getDispatch(generateCpp(schema), representation);

    const effects = schema.effects.filter(
      (effect) => effect.representation === representation,
    );

    for (const effect of effects) {
      const args = [
        "image",
        ...effect.parameters.map((parameter) => `config.${parameter.name}`),
      ];

      assert.ok(
        content.includes(`${effect.function}(${args.join(", ")});`),
        `Missing function invocation: ${effect.function}`,
      );
    }
  });

  test(`generates a valid ${representation} conditional chain`, () => {
    const content = getDispatch(generateCpp(schema), representation);

    const conditions = [
      ...content.matchAll(/(else )?if constexpr \(std::is_same_v<T, (\w+)>\)/g),
    ];

    const effects = schema.effects.filter(
      (effect) => effect.representation === representation,
    );

    assert.equal(conditions.length, effects.length);

    assert.equal(conditions[0][1], undefined);

    for (const condition of conditions.slice(1)) {
      assert.equal(condition[1], "else ");
    }

    assert.deepEqual(
      conditions.map((condition) => condition[2]),
      effects.map((effect) => effect.config),
    );
  });

  test(`excludes other representations from ${representation} dispatch`, () => {
    const content = getDispatch(generateCpp(schema), representation);

    const otherEffects = schema.effects.filter(
      (effect) => effect.representation !== representation,
    );

    for (const effect of otherEffects) {
      assert.ok(!content.includes(`std::is_same_v<T, ${effect.config}>`));
    }
  });
}

// Extensibility

test("automatically adds new decoded effects to the variant and dispatch", () => {
  const input = createSchema();

  input.effects.push({
    name: "example",
    description: "Example decoded effect.",
    representation: "decoded",
    category: "decoded",
    config: "ExampleEffect",
    function: "example",
    binding: "example",
    parameters: [
      {
        name: "intensity",
        type: "number",
        description: "Effect intensity.",
        default: 0.5,
      },
    ],
  });

  input.manifest.effects.push("example");

  const files = generateCpp(input);

  const alternatives = getVariantAlternatives(
    getFile(files, "decoded_variant.inc"),
  );

  assert.equal(alternatives.at(-1), "ExampleEffect");

  const dispatch = getDispatch(files, "decoded");

  assert.ok(
    dispatch.includes("else if constexpr (std::is_same_v<T, ExampleEffect>)"),
  );

  assert.ok(dispatch.includes("example(image, config.intensity);"));
});

test("automatically adds new encoded effects to the variant and dispatch", () => {
  const input = createSchema();

  input.effects.push({
    name: "example-encoded",
    description: "Example encoded effect.",
    representation: "encoded",
    category: "raw",
    config: "ExampleEncodedEffect",
    function: "example_encoded",
    binding: "exampleEncoded",
    parameters: [
      {
        name: "seed",
        type: "uint32",
        description: "Random seed.",
        default: {
          constant: "DEFAULT_SEED",
        },
      },
      {
        name: "range",
        type: "byte-range",
        description: "Optional byte range.",
        optional: true,
        nativeDefault: true,
        functionDefault: true,
      },
    ],
  });

  input.manifest.effects.push("example-encoded");

  const files = generateCpp(input);

  const alternatives = getVariantAlternatives(
    getFile(files, "encoded_variant.inc"),
  );

  assert.equal(alternatives.at(-1), "ExampleEncodedEffect");

  const dispatch = getDispatch(files, "encoded");

  assert.ok(
    dispatch.includes(
      "else if constexpr (std::is_same_v<T, ExampleEncodedEffect>)",
    ),
  );

  assert.ok(
    dispatch.includes("example_encoded(image, config.seed, config.range);"),
  );
});

test("reflects schema parameter ordering in dispatch", () => {
  const input = createSchema();

  const effect = getEffect(input, "flip-bits");

  effect.parameters.reverse();

  const dispatch = getDispatch(generateCpp(input), "decoded");

  assert.ok(
    dispatch.includes("flip_bits(image, config.seed, config.probability);"),
  );
});

test("reflects schema effect ordering in variants and dispatch", () => {
  const input = createSchema();

  input.effects.reverse();
  input.manifest.effects.reverse();

  const files = generateCpp(input);

  for (const representation of ["decoded", "encoded"]) {
    const expected = input.effects
      .filter((effect) => effect.representation === representation)
      .map((effect) => effect.config);

    const alternatives = getVariantAlternatives(
      getFile(files, `${representation}_variant.inc`),
    );

    assert.deepEqual(alternatives, expected);

    const dispatch = getDispatch(files, representation);

    const actual = [...dispatch.matchAll(/std::is_same_v<T, (\w+)>/g)].map(
      (match) => match[1],
    );

    assert.deepEqual(actual, expected);
  }
});
