import assert from "node:assert/strict";
import { test } from "node:test";

import {
  isParameterType,
  getParameterType,
  cppType,
  typescriptType,
  wasmTypescriptType,
  cliType,
} from "../../scripts/codegen/types.mjs";

const primitiveTypes = [
  {
    type: "number",
    cpp: "double",
    typescript: "number",
    cli: "number",
  },
  {
    type: "integer",
    cpp: "int",
    typescript: "number",
    cli: "integer",
  },
  {
    type: "uint32",
    cpp: "std::uint32_t",
    typescript: "number",
    cli: "integer",
  },
  {
    type: "size",
    cpp: "std::size_t",
    typescript: "number",
    cli: "integer",
  },
  {
    type: "boolean",
    cpp: "bool",
    typescript: "boolean",
    cli: "boolean",
  },
  {
    type: "string",
    cpp: "std::string",
    typescript: "string",
    cli: "string",
  },
];

for (const expected of primitiveTypes) {
  const parameter = {
    type: expected.type,
  };

  test(`recognizes parameter type ${expected.type}`, () => {
    assert.equal(isParameterType(expected.type), true);
  });

  test(`maps ${expected.type} to C++`, () => {
    assert.equal(cppType(parameter), expected.cpp);
  });

  test(`maps ${expected.type} to TypeScript`, () => {
    assert.equal(typescriptType(parameter), expected.typescript);
  });

  test(`maps ${expected.type} to direct WASM TypeScript`, () => {
    assert.equal(wasmTypescriptType(parameter), expected.typescript);
  });

  test(`maps ${expected.type} to CLI`, () => {
    assert.equal(cliType(parameter), expected.cli);
  });
}

test("recognizes enum parameters", () => {
  assert.equal(isParameterType("enum"), true);
});

test("recognizes byte-range parameters", () => {
  assert.equal(isParameterType("byte-range"), true);
});

test("returns the registered type descriptor", () => {
  assert.deepEqual(getParameterType("integer"), {
    cpp: "int",
    typescript: "number",
    cli: "integer",
  });
});

for (const name of [
  "unknown",
  "float",
  "object",
  "toString",
  "constructor",
  "__proto__",
]) {
  test(`rejects unknown parameter type ${name}`, () => {
    assert.equal(isParameterType(name), false);

    assert.throws(() => getParameterType(name), /Unknown parameter type/);
  });
}

for (const name of ["ScanlineDirection", "DitherAlgorithm"]) {
  const parameter = {
    type: "enum",
    enum: name,
  };

  test(`maps ${name} to C++`, () => {
    assert.equal(cppType(parameter), name);
  });

  test(`maps ${name} to TypeScript`, () => {
    assert.equal(typescriptType(parameter), name);
  });

  test(`maps ${name} to direct WASM TypeScript`, () => {
    assert.equal(wasmTypescriptType(parameter), `Wasm${name}`);
  });

  test(`maps ${name} to CLI enum type`, () => {
    assert.equal(cliType(parameter), "enum");
  });
}

test("maps byte ranges to optional C++ values", () => {
  assert.equal(cppType({ type: "byte-range" }), "std::optional<ByteRange>");
});

test("maps byte ranges to TypeScript", () => {
  assert.equal(typescriptType({ type: "byte-range" }), "ByteRange");
});

test("maps byte ranges to nullable direct WASM arguments", () => {
  assert.equal(
    wasmTypescriptType({ type: "byte-range" }),
    "ByteRange | null | undefined",
  );
});

test("byte ranges have no ordinary CLI type", () => {
  assert.equal(cliType({ type: "byte-range" }), null);
});

test("supports mapped CLI values", () => {
  assert.equal(
    cliType({
      type: "boolean",
      cli: {
        values: {
          ascending: true,
          descending: false,
        },
      },
    }),
    "ascending|descending",
  );
});

test("rejects unknown types during C++ conversion", () => {
  assert.throws(() => cppType({ type: "unknown" }), /Unknown parameter type/);
});

test("rejects unknown types during TypeScript conversion", () => {
  assert.throws(
    () => typescriptType({ type: "unknown" }),
    /Unknown parameter type/,
  );
});
