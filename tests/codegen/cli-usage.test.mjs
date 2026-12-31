import assert from "node:assert/strict";
import { test } from "node:test";

import { loadSchema } from "../../scripts/codegen/schema.mjs";
import { generateCli } from "../../scripts/codegen/cli.mjs";

import {
  formatCliUsage,
  generateCliUsage,
} from "../../scripts/codegen/cli-usage.mjs";

import { GENERATED_HEADER } from "../../scripts/codegen/files.mjs";

import { cppString } from "../../scripts/codegen/cpp-values.mjs";

const schema = loadSchema();

function createSchema() {
  return structuredClone(schema);
}

function getEffect(input, name) {
  const effect = input.effects.find((effect) => effect.name === name);

  assert.ok(effect, `Missing effect: ${name}`);

  return effect;
}

function getParameter(input, effectName, parameterName) {
  const parameter = getEffect(input, effectName).parameters.find(
    (parameter) => parameter.name === parameterName,
  );

  assert.ok(parameter, `Missing parameter: ${parameterName}`);

  return parameter;
}

function getEffectUsage(usage, name) {
  const lines = usage.split("\n");
  const start = lines.indexOf(`  ${name}`);

  assert.notEqual(start, -1, `Missing usage for effect: ${name}`);

  const content = [];

  for (let index = start + 1; index < lines.length; index++) {
    const line = lines[index];

    if (line !== "" && !line.startsWith("    ")) {
      break;
    }

    content.push(line);
  }

  return content.join("\n").trimEnd();
}

// General formatting

test("generates all effect categories", () => {
  const usage = formatCliUsage(schema);

  assert.match(usage, /^Decoded effects:/m);
  assert.match(usage, /^Raw encoded effects:/m);
  assert.match(usage, /^JPEG-aware encoded effects:/m);
});

test("preserves category ordering", () => {
  const usage = formatCliUsage(schema);

  const decoded = usage.indexOf("Decoded effects:");
  const raw = usage.indexOf("Raw encoded effects:");
  const jpeg = usage.indexOf("JPEG-aware encoded effects:");

  assert.ok(decoded < raw);
  assert.ok(raw < jpeg);
});

test("generates deterministic usage", () => {
  assert.equal(formatCliUsage(schema), formatCliUsage(schema));
});

test("does not modify the schema", () => {
  const input = createSchema();
  const original = structuredClone(input);

  formatCliUsage(input);
  generateCliUsage(input);

  assert.deepEqual(input, original);
});

test("usage ends with a newline", () => {
  assert.ok(formatCliUsage(schema).endsWith("\n"));
});

test("omits empty categories", () => {
  const input = createSchema();

  input.effects = input.effects.filter((effect) => effect.category !== "jpeg");

  const usage = formatCliUsage(input);

  assert.ok(!usage.includes("JPEG-aware encoded effects:"));
});

// Effect coverage

test("documents every effect", () => {
  const usage = formatCliUsage(schema);

  const names = [...usage.matchAll(/^ {2}([a-z0-9-]+)$/gm)].map(
    (match) => match[1],
  );

  assert.deepEqual(
    names,
    schema.effects.map((effect) => effect.name),
  );
});

for (const effect of schema.effects) {
  test(`documents the description of ${effect.name}`, () => {
    const usage = getEffectUsage(formatCliUsage(schema), effect.name);

    assert.ok(usage.includes(effect.description));
  });

  test(`documents parameters for ${effect.name}`, () => {
    const usage = getEffectUsage(formatCliUsage(schema), effect.name);

    for (const parameter of effect.parameters) {
      assert.ok(usage.includes(parameter.description));
    }
  });
}

test("documents parameterless effects", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "invert");

  assert.ok(!usage.includes("--"));
});

// Parameter types

test("documents numeric parameters", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "flip-bits");

  assert.ok(usage.includes("--probability <number>"));
});

test("documents integer parameters", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "shift-rb");

  assert.ok(usage.includes("--offset <integer>"));
});

test("documents unsigned integer parameters", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "flip-bits");

  assert.ok(usage.includes("--seed <unsigned integer>"));
});

test("documents size parameters", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "swap-blocks");

  assert.ok(usage.includes("--block-size <unsigned integer>"));
});

test("documents boolean parameters", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "dither");

  assert.ok(usage.includes("--monochrome <true|false>"));
});

test("documents enum choices", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "scanlines");

  assert.ok(usage.includes("--direction <horizontal|vertical|both>"));
});

test("documents dithering algorithm choices", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "dither");

  assert.ok(usage.includes("--algorithm <ordered|floyd-steinberg|atkinson>"));
});

test("documents mapped parameter choices", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "pixel-sort");

  assert.ok(usage.includes("--order <ascending|descending>"));

  assert.ok(!usage.includes("--ascending"));
});

test("documents string parameters", () => {
  const input = createSchema();

  getEffect(input, "invert").parameters.push({
    name: "label",
    type: "string",
    description: "Example label.",
    default: "corrupt",
  });

  const usage = getEffectUsage(formatCliUsage(input), "invert");

  assert.ok(usage.includes("--label <string>"));
  assert.ok(usage.includes('Default: "corrupt".'));
});

// Defaults

test("documents numeric defaults", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "flip-bits");

  assert.ok(usage.includes("Default: 0.02."));
});

test("documents constant defaults", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "flip-bits");

  assert.ok(usage.includes("Default: 58."));
});

test("documents zero defaults", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "pixel-sort");

  assert.ok(usage.includes("Default: 0."));
});

test("documents boolean defaults", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "dither");

  assert.ok(usage.includes("Default: true."));
});

test("documents enum defaults", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "dither");

  assert.ok(usage.includes('Default: "ordered".'));
});

test("documents CLI-facing mapped defaults", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "pixel-sort");

  assert.ok(usage.includes('Default: "ascending".'));

  assert.ok(!usage.includes("Default: true."));
});

test("reflects updated constant defaults", () => {
  const input = createSchema();

  input.constants.DEFAULT_SEED = 123;

  const usage = formatCliUsage(input);

  assert.ok(usage.includes("Default: 123."));
  assert.ok(!usage.includes("Default: 58."));
});

test("reflects updated numeric defaults", () => {
  const input = createSchema();

  getParameter(input, "flip-bits", "probability").default = 0.5;

  const usage = getEffectUsage(formatCliUsage(input), "flip-bits");

  assert.ok(usage.includes("Default: 0.5."));
});

test("reflects false boolean defaults", () => {
  const input = createSchema();

  getParameter(input, "dither", "monochrome").default = false;

  const usage = getEffectUsage(formatCliUsage(input), "dither");

  assert.ok(usage.includes("Default: false."));
});

test("reflects updated mapped defaults", () => {
  const input = createSchema();

  getParameter(input, "pixel-sort", "ascending").default = false;

  const usage = getEffectUsage(formatCliUsage(input), "pixel-sort");

  assert.ok(usage.includes('Default: "descending".'));
});

// Bounds

test("documents minimum and maximum bounds", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "flip-bits");

  assert.ok(usage.includes("Range: 0-1."));
});

test("documents minimum-only bounds", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "shift-rb");

  assert.ok(usage.includes("Minimum: 0."));
});

test("documents maximum-only bounds", () => {
  const input = createSchema();

  const parameter = getParameter(input, "shift-rb", "offset");

  delete parameter.minimum;
  parameter.maximum = 100;

  const usage = getEffectUsage(formatCliUsage(input), "shift-rb");

  assert.ok(usage.includes("Maximum: 100."));
});

test("reflects updated bounds", () => {
  const input = createSchema();

  getParameter(input, "dither", "levels").maximum = 128;

  const usage = getEffectUsage(formatCliUsage(input), "dither");

  assert.ok(usage.includes("Range: 2-128."));
});

// Conditional constraints

test("documents conditional dithering constraints", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "dither");

  assert.ok(
    usage.includes("Allowed values when --algorithm ordered: 2, 4, 8."),
  );
});

test("reflects updated conditional constraints", () => {
  const input = createSchema();

  getParameter(
    input,
    "dither",
    "matrix_size",
  ).constraints[0].allowedValues.push(16);

  const usage = getEffectUsage(formatCliUsage(input), "dither");

  assert.ok(
    usage.includes("Allowed values when --algorithm ordered: 2, 4, 8, 16."),
  );
});

test("uses CLI-facing names in constraint conditions", () => {
  const input = createSchema();

  getParameter(input, "pixel-sort", "min_luma").constraints = [
    {
      when: {
        ascending: false,
      },
      allowedValues: [0, 20],
    },
  ];

  const usage = getEffectUsage(formatCliUsage(input), "pixel-sort");

  assert.ok(usage.includes("Allowed values when --order descending: 0, 20."));
});

// Byte ranges

test("documents paired byte-range options", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "flip-encoded-bits");

  assert.ok(
    usage.includes("--begin <unsigned integer> --end <unsigned integer>"),
  );

  assert.ok(usage.includes("Both options must be supplied together."));
});

test("documents byte-range boundary semantics", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "replace-bytes");

  assert.ok(usage.includes("Begin is inclusive; end is exclusive."));
});

test("documents the default byte range", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "swap-blocks");

  assert.ok(usage.includes("Default: entire encoded image."));
});

test("does not document byte ranges for JPEG-aware effects", () => {
  const usage = getEffectUsage(formatCliUsage(schema), "flip-jpeg-bits");

  assert.ok(!usage.includes("--begin"));
  assert.ok(!usage.includes("--end"));
});

// Extensibility

test("reflects CLI option name overrides", () => {
  const input = createSchema();

  getParameter(input, "dither", "matrix_size").cli = {
    name: "matrix",
  };

  const usage = getEffectUsage(formatCliUsage(input), "dither");

  assert.ok(usage.includes("--matrix <integer>"));
  assert.ok(!usage.includes("--matrix-size"));
});

test("reflects newly added enum values", () => {
  const input = createSchema();

  input.enums.ScanlineDirection.values.diagonal = "Diagonal";

  const usage = getEffectUsage(formatCliUsage(input), "scanlines");

  assert.ok(usage.includes("--direction <horizontal|vertical|both|diagonal>"));
});

test("automatically documents new effects", () => {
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
        minimum: 0,
        maximum: 1,
      },
    ],
  });

  input.manifest.effects.push("example");

  const usage = getEffectUsage(formatCliUsage(input), "example");

  assert.ok(usage.includes("Example decoded effect."));

  assert.ok(usage.includes("--intensity <number>"));

  assert.ok(usage.includes("Default: 0.5."));
  assert.ok(usage.includes("Range: 0-1."));
});

// C++ generation

test("generates a C++ output expression", () => {
  const content = generateCliUsage(schema);

  assert.match(content, /std::cout <</);
  assert.ok(content.trimEnd().endsWith(";"));
});

test("includes the generated source header", () => {
  assert.ok(generateCliUsage(schema).startsWith(`${GENERATED_HEADER}\n`));
});

test("preserves every formatted usage line", () => {
  const usage = formatCliUsage(schema);
  const content = generateCliUsage(schema);

  const expected = usage
    .split("\n")
    .slice(0, -1)
    .map((line) => cppString(`${line}\n`));

  for (const literal of expected) {
    assert.ok(content.includes(literal));
  }
});

test("escapes quotes and backslashes in descriptions", () => {
  const input = createSchema();

  const description = 'An effect with "quotes" and a \\ backslash.';

  getEffect(input, "invert").description = description;

  const content = generateCliUsage(input);

  assert.ok(content.includes(cppString(`    ${description}\n`)));
});

test("registers usage in the CLI generator", () => {
  const files = generateCli(schema);

  assert.equal(
    files.get("src/generated/cli_usage.inc"),
    generateCliUsage(schema),
  );
});

test("generates deterministic C++ usage", () => {
  assert.equal(generateCliUsage(schema), generateCliUsage(schema));
});
