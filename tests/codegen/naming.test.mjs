import assert from "node:assert/strict";
import { test } from "node:test";

import {
  toCamelCase,
  toKebabCase,
  parameterNames,
} from "../../scripts/codegen/naming.mjs";

test("converts snake case to camel case", () => {
  assert.equal(toCamelCase("matrix_size"), "matrixSize");
});

test("converts multiple underscores to camel case", () => {
  assert.equal(toCamelCase("maximum_block_size"), "maximumBlockSize");
});

test("preserves single-word camel case names", () => {
  assert.equal(toCamelCase("probability"), "probability");
});

test("converts snake case to kebab case", () => {
  assert.equal(toKebabCase("matrix_size"), "matrix-size");
});

test("converts multiple underscores to kebab case", () => {
  assert.equal(toKebabCase("maximum_block_size"), "maximum-block-size");
});

test("preserves single-word kebab case names", () => {
  assert.equal(toKebabCase("seed"), "seed");
});

test("derives parameter names for every interface", () => {
  assert.deepEqual(parameterNames({ name: "matrix_size" }), {
    cpp: "matrix_size",
    typescript: "matrixSize",
    cli: "--matrix-size",
  });
});

test("derives names for single-word parameters", () => {
  assert.deepEqual(parameterNames({ name: "probability" }), {
    cpp: "probability",
    typescript: "probability",
    cli: "--probability",
  });
});

test("supports explicit CLI name overrides", () => {
  assert.deepEqual(
    parameterNames({
      name: "ascending",
      cli: {
        name: "order",
      },
    }),
    {
      cpp: "ascending",
      typescript: "ascending",
      cli: "--order",
    },
  );
});

test("uses derived CLI names when only values are overridden", () => {
  assert.deepEqual(
    parameterNames({
      name: "sort_order",
      cli: {
        values: {
          ascending: true,
          descending: false,
        },
      },
    }),
    {
      cpp: "sort_order",
      typescript: "sortOrder",
      cli: "--sort-order",
    },
  );
});

test("does not modify the original parameter", () => {
  const parameter = Object.freeze({
    name: "matrix_size",
    cli: Object.freeze({
      name: "matrix",
    }),
  });

  parameterNames(parameter);

  assert.deepEqual(parameter, {
    name: "matrix_size",
    cli: {
      name: "matrix",
    },
  });
});
