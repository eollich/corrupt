import assert from "node:assert/strict";
import { test } from "node:test";

import { loadSchema } from "../../scripts/codegen/schema.mjs";
import { generateCli } from "../../scripts/codegen/cli.mjs";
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

  assert.ok(parameter);

  return parameter;
}

function getFile(files, filename) {
  const content = files.get(`src/generated/${filename}`);

  assert.equal(typeof content, "string", `Missing generated file: ${filename}`);

  return content;
}

function getEffectNames(content) {
  return [...content.matchAll(/if \(name == "([^"]+)"\)/g)].map(
    (match) => match[1],
  );
}

// General generation

test("generates the required CLI files", () => {
  const files = generateCli(schema);

  for (const filename of [
    "cli_value_parsers.inc",
    "cli_decoded_effects.inc",
    "cli_encoded_effects.inc",
    "cli_classification.inc",
    "cli_usage.inc",
  ]) {
    getFile(files, filename);
  }
});

test("generates deterministic CLI output", () => {
  assert.deepEqual(generateCli(schema), generateCli(schema));
});

test("does not modify the schema", () => {
  const input = createSchema();
  const original = structuredClone(input);

  generateCli(input);

  assert.deepEqual(input, original);
});

test("adds generated source headers", () => {
  for (const content of generateCli(schema).values()) {
    assert.ok(content.startsWith(`${GENERATED_HEADER}\n`));
  }
});

test("generated CLI files end with newlines", () => {
  for (const content of generateCli(schema).values()) {
    assert.ok(content.endsWith("\n"));
  }
});

// Enum parsers

test("generates the scanline direction parser", () => {
  const content = getFile(generateCli(schema), "cli_value_parsers.inc");

  assert.match(
    content,
    /ScanlineDirection parse_direction\(std::string_view value\)/,
  );
});

test("generates the dithering algorithm parser", () => {
  const content = getFile(generateCli(schema), "cli_value_parsers.inc");

  assert.match(
    content,
    /DitherAlgorithm parse_dither_algorithm\(std::string_view value\)/,
  );
});

for (const [name, definition] of Object.entries(schema.enums)) {
  test(`generates every ${name} serialized value`, () => {
    const content = getFile(generateCli(schema), "cli_value_parsers.inc");

    for (const [value, member] of Object.entries(definition.values)) {
      assert.ok(
        content.includes(
          [
            `  if (value == "${value}") {`,
            `    return ${name}::${member};`,
            "  }",
          ].join("\n"),
        ),
      );
    }
  });
}

test("generates newly added enum members", () => {
  const input = createSchema();

  input.enums.ScanlineDirection.values.diagonal = "Diagonal";

  const content = getFile(generateCli(input), "cli_value_parsers.inc");

  assert.match(content, /return ScanlineDirection::Diagonal;/);
});

test("generates parsers for newly added enums", () => {
  const input = createSchema();

  input.enums.ColorMode = {
    values: {
      monochrome: "Monochrome",
      color: "Color",
    },
  };

  const content = getFile(generateCli(input), "cli_value_parsers.inc");

  assert.match(content, /ColorMode parse_color_mode\(std::string_view value\)/);
});

test("generates errors for invalid enum values", () => {
  const content = getFile(generateCli(schema), "cli_value_parsers.inc");

  assert.ok(
    content.includes(
      'throw std::invalid_argument("Invalid direction " + std::string(value));',
    ),
  );

  assert.ok(
    content.includes(
      'throw std::invalid_argument("Invalid dithering algorithm: " + std::string(value));',
    ),
  );
});

// Mapped values

test("generates mapped pixel-sort values", () => {
  const content = getFile(generateCli(schema), "cli_value_parsers.inc");

  assert.match(
    content,
    /bool parse_pixel_sort_ascending\(std::string_view value\)/,
  );

  assert.match(content, /if \(value == "ascending"\) \{\s*return true;/);

  assert.match(content, /if \(value == "descending"\) \{\s*return false;/);
});

test("generates errors for invalid mapped values", () => {
  const content = getFile(generateCli(schema), "cli_value_parsers.inc");

  assert.ok(
    content.includes(
      'throw std::invalid_argument("Invalid sort order: " + std::string(value));',
    ),
  );
});

// Effect parsing

for (const representation of ["decoded", "encoded"]) {
  test(`validates remaining options for every ${representation} effect`, () => {
    const content = getFile(
      generateCli(schema),
      `cli_${representation}_effects.inc`,
    );

    const effectCount = schema.effects.filter(
      (effect) => effect.representation === representation,
    ).length;

    const validations = [
      ...content.matchAll(/validate_options\(name, args\);/g),
    ];

    assert.equal(validations.length, effectCount);
  });
}

test("generates parameterless effect configurations", () => {
  const content = getFile(generateCli(schema), "cli_decoded_effects.inc");

  assert.match(
    content,
    /if \(name == "invert"\) \{\s*InvertEffect effect\{\};/,
  );
});

test("generates numeric CLI parsers", () => {
  const content = getFile(generateCli(schema), "cli_decoded_effects.inc");

  assert.ok(
    content.includes(
      '.probability = get_number<double>(args, "--probability", 0.02),',
    ),
  );
});

test("generates integer CLI parsers", () => {
  const content = getFile(generateCli(schema), "cli_decoded_effects.inc");

  assert.ok(
    content.includes('.offset = get_number<int>(args, "--offset", 20),'),
  );
});

test("generates unsigned seed parsers", () => {
  const content = getFile(generateCli(schema), "cli_decoded_effects.inc");

  assert.ok(
    content.includes('.seed = get_number<std::uint32_t>(args, "--seed", 58),'),
  );
});

test("generates size parsers", () => {
  const content = getFile(generateCli(schema), "cli_encoded_effects.inc");

  assert.ok(
    content.includes(
      '.block_size = get_number<std::size_t>(args, "--block-size", 16),',
    ),
  );
});

test("generates boolean parsers", () => {
  const content = getFile(generateCli(schema), "cli_decoded_effects.inc");

  assert.ok(
    content.includes(
      '.monochrome = parse_bool(get_string(args, "--monochrome", "true")),',
    ),
  );
});

test("generates enum parameter parsers", () => {
  const content = getFile(generateCli(schema), "cli_decoded_effects.inc");

  assert.ok(
    content.includes(
      '.direction = parse_direction(get_string(args, "--direction", "horizontal")),',
    ),
  );
});

test("generates mapped parameter parsers", () => {
  const content = getFile(generateCli(schema), "cli_decoded_effects.inc");

  assert.ok(
    content.includes(
      '.ascending = parse_pixel_sort_ascending(get_string(args, "--order", "ascending")),',
    ),
  );
});

test("generates byte-range parsers", () => {
  const content = getFile(generateCli(schema), "cli_encoded_effects.inc");

  assert.match(content, /\.range = parse_range\(args\),/);
});

test("generates byte-range parsers only for effects with ranges", () => {
  const content = getFile(generateCli(schema), "cli_encoded_effects.inc");

  const expected = schema.effects
    .filter((effect) => effect.representation === "encoded")
    .filter((effect) =>
      effect.parameters.some((parameter) => parameter.type === "byte-range"),
    ).length;

  const actual = [...content.matchAll(/\.range = parse_range\(args\),/g)]
    .length;

  assert.equal(actual, expected);
});

test("generates string parameter parsers", () => {
  const input = createSchema();

  getEffect(input, "invert").parameters.push({
    name: "label",
    type: "string",
    description: "Example label.",
    default: "corrupt",
  });

  const content = getFile(generateCli(input), "cli_decoded_effects.inc");

  assert.ok(
    content.includes(
      '.label = std::string(get_string(args, "--label", "corrupt")),',
    ),
  );
});

// Default propagation

test("reflects changes to numeric defaults", () => {
  const input = createSchema();

  getParameter(input, "flip-bits", "probability").default = 0.5;

  const content = getFile(generateCli(input), "cli_decoded_effects.inc");

  assert.ok(content.includes('get_number<double>(args, "--probability", 0.5)'));
});

test("reflects changes to constant defaults", () => {
  const input = createSchema();

  input.constants.DEFAULT_SEED = 123;

  const files = generateCli(input);

  for (const filename of [
    "cli_decoded_effects.inc",
    "cli_encoded_effects.inc",
  ]) {
    const content = getFile(files, filename);

    assert.ok(
      content.includes('get_number<std::uint32_t>(args, "--seed", 123)'),
    );

    assert.ok(
      !content.includes('get_number<std::uint32_t>(args, "--seed", 58)'),
    );
  }
});

test("reflects changes to boolean defaults", () => {
  const input = createSchema();

  getParameter(input, "dither", "monochrome").default = false;

  const content = getFile(generateCli(input), "cli_decoded_effects.inc");

  assert.ok(
    content.includes('parse_bool(get_string(args, "--monochrome", "false"))'),
  );
});

test("reflects changes to enum defaults", () => {
  const input = createSchema();

  getParameter(input, "dither", "algorithm").default = "atkinson";

  const content = getFile(generateCli(input), "cli_decoded_effects.inc");

  assert.ok(
    content.includes(
      'parse_dither_algorithm(get_string(args, "--algorithm", "atkinson"))',
    ),
  );
});

test("reflects changes to mapped defaults", () => {
  const input = createSchema();

  getParameter(input, "pixel-sort", "ascending").default = false;

  const content = getFile(generateCli(input), "cli_decoded_effects.inc");

  assert.ok(
    content.includes(
      'parse_pixel_sort_ascending(get_string(args, "--order", "descending"))',
    ),
  );
});

test("reflects changes to CLI option overrides", () => {
  const input = createSchema();

  getParameter(input, "dither", "matrix_size").cli = {
    name: "matrix",
  };

  const content = getFile(generateCli(input), "cli_decoded_effects.inc");

  assert.ok(content.includes('get_number<int>(args, "--matrix", 4)'));
});

// Classification

test("classifies every encoded effect", () => {
  const content = getFile(generateCli(schema), "cli_classification.inc");

  const expected = schema.effects
    .filter((effect) => effect.representation === "encoded")
    .map((effect) => effect.name);

  const actual = [...content.matchAll(/name == "([^"]+)"/g)].map(
    (match) => match[1],
  );

  assert.deepEqual(actual, expected);
});

test("does not classify decoded effects as encoded", () => {
  const content = getFile(generateCli(schema), "cli_classification.inc");

  for (const effect of schema.effects.filter(
    (effect) => effect.representation === "decoded",
  )) {
    assert.ok(!content.includes(`name == "${effect.name}"`));
  }
});

test("does not classify representation transitions as effects", () => {
  const content = getFile(generateCli(schema), "cli_classification.inc");

  assert.ok(!content.includes('name == "decode"'));
  assert.ok(!content.includes('name == "encode"'));
});

// Extensibility

test("automatically generates parsers for new decoded effects", () => {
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

  const content = getFile(generateCli(input), "cli_decoded_effects.inc");

  assert.match(content, /if \(name == "example"\)/);

  assert.ok(
    content.includes(
      '.intensity = get_number<double>(args, "--intensity", 0.5),',
    ),
  );
});

test("automatically generates and classifies new encoded effects", () => {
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
    ],
  });

  input.manifest.effects.push("example-encoded");

  const files = generateCli(input);

  assert.match(
    getFile(files, "cli_encoded_effects.inc"),
    /if \(name == "example-encoded"\)/,
  );

  assert.match(
    getFile(files, "cli_classification.inc"),
    /name == "example-encoded"/,
  );
});
