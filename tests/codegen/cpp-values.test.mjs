import assert from "node:assert/strict";
import { test } from "node:test";

import { loadSchema } from "../../scripts/codegen/schema.mjs";

import {
  cppString,
  cppValue,
  cppDefault,
} from "../../scripts/codegen/cpp-values.mjs";

const schema = loadSchema();

test("generates ordinary C++ string literals", () => {
  assert.equal(cppString("corrupt"), '"corrupt"');
});

test("escapes double quotes", () => {
  assert.equal(cppString('a"b'), String.raw`"a\"b"`);
});

test("escapes backslashes", () => {
  assert.equal(cppString("a\\b"), String.raw`"a\\b"`);
});

test("escapes newline characters", () => {
  assert.equal(cppString("a\nb"), String.raw`"a\nb"`);
});

test("escapes carriage returns", () => {
  assert.equal(cppString("a\rb"), String.raw`"a\rb"`);
});

test("escapes tab characters", () => {
  assert.equal(cppString("a\tb"), String.raw`"a\tb"`);
});

test("supports empty strings", () => {
  assert.equal(cppString(""), '""');
});

for (const [type, value, expected] of [
  ["number", 0.25, "0.25"],
  ["number", 1, "1.0"],
  ["number", 0, "0.0"],
  ["number", -2, "-2.0"],
  ["number", 1e21, "1e+21"],
  ["number", 1e-8, "1e-8"],
  ["integer", -10, "-10"],
  ["uint32", 58, "58"],
  ["uint32", 4294967295, "4294967295"],
  ["size", 16, "16"],
  ["boolean", true, "true"],
  ["boolean", false, "false"],
  ["string", "corrupt", '"corrupt"'],
]) {
  test(`generates ${type} literal ${value}`, () => {
    assert.equal(cppValue({ type }, value, schema), expected);
  });
}

test("generates enum values", () => {
  assert.equal(
    cppValue(
      {
        type: "enum",
        enum: "ScanlineDirection",
      },
      "vertical",
      schema,
    ),
    "ScanlineDirection::Vertical",
  );
});

test("generates absent byte ranges", () => {
  assert.equal(
    cppValue({ type: "byte-range" }, undefined, schema),
    "std::nullopt",
  );
});

test("resolves constant defaults", () => {
  assert.equal(
    cppDefault(
      {
        type: "uint32",
        default: {
          constant: "DEFAULT_SEED",
        },
      },
      schema,
    ),
    "58",
  );
});

test("reflects updated constant values", () => {
  const input = structuredClone(schema);

  input.constants.DEFAULT_SEED = 123;

  assert.equal(
    cppDefault(
      {
        type: "uint32",
        default: {
          constant: "DEFAULT_SEED",
        },
      },
      input,
    ),
    "123",
  );
});

test("preserves false defaults", () => {
  assert.equal(
    cppDefault(
      {
        type: "boolean",
        default: false,
      },
      schema,
    ),
    "false",
  );
});

test("preserves zero defaults", () => {
  assert.equal(
    cppDefault(
      {
        type: "integer",
        default: 0,
      },
      schema,
    ),
    "0",
  );
});

test("rejects unsupported value types", () => {
  assert.throws(
    () => cppValue({ type: "unknown" }, 1, schema),
    /Unsupported C\+\+ value type/,
  );
});
