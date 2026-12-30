import assert from "node:assert/strict";
import { test } from "node:test";

import { loadSchema } from "../../scripts/codegen/schema.mjs";

import {
  resolveDefault,
  validateConstants,
  validateEnums,
  validateManifest,
  validateSchema,
} from "../../scripts/codegen/validation.mjs";

const validSchema = loadSchema();

function createSchema() {
  return structuredClone(validSchema);
}

function getEffect(schema, name) {
  const effect = schema.effects.find((effect) => effect.name === name);

  assert.ok(effect, `Missing test effect: ${name}`);

  return effect;
}

function getParameter(schema, effectName, parameterName) {
  const parameter = getEffect(schema, effectName).parameters.find(
    (parameter) => parameter.name === parameterName,
  );

  assert.ok(parameter, `Missing test parameter: ${parameterName}`);

  return parameter;
}

function rejectSchema(name, mutate, expected) {
  test(name, () => {
    const schema = createSchema();

    mutate(schema);

    assert.throws(() => validateSchema(schema), expected);
  });
}

// Valid schema

test("accepts the canonical schema", () => {
  assert.doesNotThrow(() => {
    validateSchema(createSchema());
  });
});

test("validation does not modify the schema", () => {
  const schema = createSchema();
  const original = structuredClone(schema);

  validateSchema(schema);

  assert.deepEqual(schema, original);
});

test("accepts effects without parameters", () => {
  const schema = createSchema();

  assert.deepEqual(getEffect(schema, "invert").parameters, []);

  assert.doesNotThrow(() => validateSchema(schema));
});

// Constant resolution

test("resolves literal numeric defaults", () => {
  assert.equal(resolveDefault({ default: 2 }, {}), 2);
});

test("resolves literal string defaults", () => {
  assert.equal(resolveDefault({ default: "ordered" }, {}), "ordered");
});

test("preserves false defaults", () => {
  assert.equal(resolveDefault({ default: false }, {}), false);
});

test("preserves zero defaults", () => {
  assert.equal(resolveDefault({ default: 0 }, {}), 0);
});

test("preserves empty string defaults", () => {
  assert.equal(resolveDefault({ default: "" }, {}), "");
});

test("resolves the default seed constant", () => {
  assert.equal(
    resolveDefault(
      {
        name: "seed",
        default: {
          constant: "DEFAULT_SEED",
        },
      },
      { DEFAULT_SEED: 58 },
    ),
    58,
  );
});

test("resolves a different constant value", () => {
  assert.equal(
    resolveDefault(
      {
        name: "seed",
        default: {
          constant: "DEFAULT_SEED",
        },
      },
      { DEFAULT_SEED: 123 },
    ),
    123,
  );
});

test("returns undefined for absent defaults", () => {
  assert.equal(resolveDefault({ name: "range" }, {}), undefined);
});

test("rejects unknown constants", () => {
  assert.throws(
    () =>
      resolveDefault(
        {
          name: "seed",
          default: {
            constant: "UNKNOWN_SEED",
          },
        },
        {},
      ),
    /Unknown constant/,
  );
});

test("rejects inherited constant names", () => {
  assert.throws(
    () =>
      resolveDefault(
        {
          name: "seed",
          default: {
            constant: "toString",
          },
        },
        {},
      ),
    /Unknown constant/,
  );
});

test("rejects unknown constant reference properties", () => {
  assert.throws(
    () =>
      resolveDefault(
        {
          name: "seed",
          default: {
            constant: "DEFAULT_SEED",
            extra: true,
          },
        },
        { DEFAULT_SEED: 58 },
      ),
    /Unknown property/,
  );
});

// Constants

test("accepts supported constant value types", () => {
  assert.doesNotThrow(() =>
    validateConstants({
      DEFAULT_SEED: 58,
      ENABLED: true,
      LABEL: "corrupt",
    }),
  );
});

for (const value of [null, [], {}, Infinity, NaN]) {
  test(`rejects invalid constant value ${String(value)}`, () => {
    assert.throws(() => validateConstants({ INVALID: value }), /Invalid value/);
  });
}

test("rejects invalid constant names", () => {
  assert.throws(
    () => validateConstants({ defaultSeed: 58 }),
    /Invalid constant name/,
  );
});

// Enums

test("accepts valid enum definitions", () => {
  assert.doesNotThrow(() =>
    validateEnums({
      Example: {
        values: {
          first: "First",
          second: "Second",
        },
      },
    }),
  );
});

test("rejects empty enums", () => {
  assert.throws(
    () =>
      validateEnums({
        Example: { values: {} },
      }),
    /at least one value/,
  );
});

test("rejects duplicate enum members", () => {
  assert.throws(
    () =>
      validateEnums({
        Example: {
          values: {
            first: "First",
            second: "First",
          },
        },
      }),
    /Duplicate value/,
  );
});

test("rejects invalid enum identifiers", () => {
  assert.throws(
    () =>
      validateEnums({
        "invalid-enum": {
          values: { first: "First" },
        },
      }),
    /Invalid enum name/,
  );
});

test("rejects invalid serialized enum values", () => {
  assert.throws(
    () =>
      validateEnums({
        Example: {
          values: { FIRST: "First" },
        },
      }),
    /Invalid serialized value/,
  );
});

test("rejects invalid C++ enum members", () => {
  assert.throws(
    () =>
      validateEnums({
        Example: {
          values: { first: "invalid-member" },
        },
      }),
    /Invalid C\+\+ enum member/,
  );
});

test("rejects unknown enum properties", () => {
  assert.throws(
    () =>
      validateEnums({
        Example: {
          values: { first: "First" },
          extra: true,
        },
      }),
    /Unknown property/,
  );
});

// Manifest

test("rejects unsupported schema versions", () => {
  assert.throws(
    () =>
      validateManifest({
        version: 2,
        effects: ["invert"],
      }),
    /Unsupported schema version/,
  );
});

test("rejects empty manifests", () => {
  assert.throws(
    () =>
      validateManifest({
        version: 1,
        effects: [],
      }),
    /at least one effect/,
  );
});

test("rejects duplicate manifest entries", () => {
  assert.throws(
    () =>
      validateManifest({
        version: 1,
        effects: ["invert", "invert"],
      }),
    /Duplicate value/,
  );
});

test("rejects invalid manifest effect names", () => {
  assert.throws(
    () =>
      validateManifest({
        version: 1,
        effects: ["../invert"],
      }),
    /Invalid effect name/,
  );
});

test("rejects unknown manifest properties", () => {
  assert.throws(
    () =>
      validateManifest({
        version: 1,
        effects: ["invert"],
        extra: true,
      }),
    /Unknown property/,
  );
});

// Effect definitions

rejectSchema(
  "rejects unknown schema properties",
  (schema) => {
    schema.extra = true;
  },
  /Unknown property/,
);

rejectSchema(
  "rejects unknown effect properties",
  (schema) => {
    getEffect(schema, "invert").extra = true;
  },
  /Unknown property/,
);

rejectSchema(
  "rejects invalid effect representations",
  (schema) => {
    getEffect(schema, "invert").representation = "unknown";
  },
  /Invalid representation/,
);

rejectSchema(
  "rejects incompatible effect categories",
  (schema) => {
    getEffect(schema, "invert").category = "jpeg";
  },
  /Category does not match representation/,
);

rejectSchema(
  "rejects reserved effect names",
  (schema) => {
    schema.effects[0].name = "decode";
    schema.manifest.effects[0] = "decode";
  },
  /Reserved effect name/,
);

rejectSchema(
  "rejects missing effect descriptions",
  (schema) => {
    delete getEffect(schema, "invert").description;
  },
  /Expected a description/,
);

rejectSchema(
  "rejects invalid native function names",
  (schema) => {
    getEffect(schema, "invert").function = "invalid-name";
  },
  /Invalid "function" identifier/,
);

rejectSchema(
  "rejects invalid configuration names",
  (schema) => {
    getEffect(schema, "invert").config = "invalid-name";
  },
  /Invalid "config" identifier/,
);

rejectSchema(
  "rejects invalid binding names",
  (schema) => {
    getEffect(schema, "invert").binding = "invalid-name";
  },
  /Invalid "binding" identifier/,
);

rejectSchema(
  "rejects duplicate configuration names",
  (schema) => {
    getEffect(schema, "flip-bits").config = "InvertEffect";
  },
  /Duplicate value/,
);

rejectSchema(
  "rejects duplicate native function names",
  (schema) => {
    getEffect(schema, "flip-bits").function = "invert";
  },
  /Duplicate value/,
);

rejectSchema(
  "rejects duplicate binding names",
  (schema) => {
    getEffect(schema, "flip-bits").binding = "invert";
  },
  /Duplicate value/,
);

rejectSchema(
  "rejects effect counts inconsistent with the manifest",
  (schema) => {
    schema.effects.pop();
  },
  /Effect count does not match manifest/,
);

rejectSchema(
  "rejects effect ordering inconsistent with the manifest",
  (schema) => {
    [schema.effects[0], schema.effects[1]] = [
      schema.effects[1],
      schema.effects[0],
    ];
  },
  /Expected effect/,
);

// Parameters

rejectSchema(
  "rejects unknown parameter properties",
  (schema) => {
    getParameter(schema, "dither", "levels").minimun = 2;
  },
  /Unknown property/,
);

rejectSchema(
  "rejects invalid parameter names",
  (schema) => {
    getParameter(schema, "dither", "levels").name = "badName";
  },
  /Invalid parameter name/,
);

for (const name of ["type", "image"]) {
  rejectSchema(
    `rejects reserved parameter name ${name}`,
    (schema) => {
      getParameter(schema, "dither", "levels").name = name;
    },
    /Reserved parameter name/,
  );
}

rejectSchema(
  "rejects unknown parameter types",
  (schema) => {
    getParameter(schema, "dither", "levels").type = "float";
  },
  /Unknown parameter type/,
);

rejectSchema(
  "rejects duplicate parameter names",
  (schema) => {
    const effect = getEffect(schema, "dither");

    effect.parameters.push(structuredClone(effect.parameters[0]));
  },
  /Duplicate value/,
);

rejectSchema(
  "rejects missing parameter descriptions",
  (schema) => {
    delete getParameter(schema, "dither", "levels").description;
  },
  /Expected a description/,
);

rejectSchema(
  "rejects missing required defaults",
  (schema) => {
    delete getParameter(schema, "dither", "levels").default;
  },
  /Missing default value/,
);

rejectSchema(
  "rejects unknown enum references",
  (schema) => {
    getParameter(schema, "dither", "algorithm").enum = "UnknownAlgorithm";
  },
  /Unknown enum/,
);

rejectSchema(
  "rejects enum references on primitive parameters",
  (schema) => {
    getParameter(schema, "dither", "levels").enum = "DitherAlgorithm";
  },
  /Only enum parameters/,
);

rejectSchema(
  "rejects invalid enum defaults",
  (schema) => {
    getParameter(schema, "dither", "algorithm").default = "unknown";
  },
  /Invalid value/,
);

rejectSchema(
  "rejects non-boolean flag values",
  (schema) => {
    getParameter(schema, "dither", "levels").nativeDefault = "true";
  },
  /must be a boolean/,
);

rejectSchema(
  "rejects non-boolean defaults",
  (schema) => {
    getParameter(schema, "dither", "monochrome").default = 1;
  },
  /Invalid value/,
);

rejectSchema(
  "rejects optional primitive parameters",
  (schema) => {
    getParameter(schema, "dither", "levels").optional = true;
  },
  /Only byte-range parameters/,
);

// Numeric defaults and bounds

for (const value of [-1, 0, 1, 257, 2.5, "2", NaN, Infinity]) {
  rejectSchema(
    `rejects invalid dither level default ${String(value)}`,
    (schema) => {
      getParameter(schema, "dither", "levels").default = value;
    },
    /Invalid value|Value must/,
  );
}

for (const value of [-1, 4294967296, 58.5, "58"]) {
  rejectSchema(
    `rejects invalid seed default ${String(value)}`,
    (schema) => {
      getParameter(schema, "flip-bits", "seed").default = value;
    },
    /Invalid value/,
  );
}

for (const value of [-1, 4294967296, 1.5]) {
  rejectSchema(
    `rejects invalid size default ${value}`,
    (schema) => {
      getParameter(schema, "swap-blocks", "block_size").default = value;
    },
    /Invalid value/,
  );
}

rejectSchema(
  "rejects reversed numeric bounds",
  (schema) => {
    const parameter = getParameter(schema, "dither", "levels");

    parameter.minimum = 256;
    parameter.maximum = 2;
  },
  /Minimum must not exceed maximum/,
);

rejectSchema(
  "rejects bounds on boolean parameters",
  (schema) => {
    getParameter(schema, "dither", "monochrome").minimum = 0;
  },
  /Bounds are only supported for numeric parameters/,
);

rejectSchema(
  "rejects fractional integer bounds",
  (schema) => {
    getParameter(schema, "dither", "levels").minimum = 2.5;
  },
  /Invalid value/,
);

rejectSchema(
  "rejects non-finite number defaults",
  (schema) => {
    getParameter(schema, "flip-bits", "probability").default = Infinity;
  },
  /Invalid value/,
);

test("accepts valid numeric boundary defaults", () => {
  const schema = createSchema();

  getParameter(schema, "flip-bits", "probability").default = 0;

  getParameter(schema, "dither", "levels").default = 256;

  getParameter(schema, "flip-bits", "seed").default = 4294967295;

  assert.doesNotThrow(() => validateSchema(schema));
});

// Byte ranges

rejectSchema(
  "rejects required byte ranges",
  (schema) => {
    getParameter(schema, "swap-blocks", "range").optional = false;
  },
  /Byte ranges must be optional/,
);

rejectSchema(
  "rejects explicit byte-range defaults",
  (schema) => {
    getParameter(schema, "swap-blocks", "range").default = null;
  },
  /implicit null default/,
);

rejectSchema(
  "rejects ordinary CLI overrides on byte ranges",
  (schema) => {
    getParameter(schema, "swap-blocks", "range").cli = {
      name: "range",
    };
  },
  /dedicated CLI options/,
);

// CLI overrides

rejectSchema(
  "rejects invalid CLI option names",
  (schema) => {
    getParameter(schema, "pixel-sort", "ascending").cli.name = "--order";
  },
  /Invalid CLI option name/,
);

rejectSchema(
  "rejects empty CLI value mappings",
  (schema) => {
    getParameter(schema, "pixel-sort", "ascending").cli.values = {};
  },
  /at least one mapped value/,
);

rejectSchema(
  "rejects incompatible CLI mapped values",
  (schema) => {
    getParameter(schema, "pixel-sort", "ascending").cli.values = {
      ascending: "true",
      descending: false,
    };
  },
  /Invalid value/,
);

rejectSchema(
  "rejects duplicate CLI mapped values",
  (schema) => {
    getParameter(schema, "pixel-sort", "ascending").cli.values = {
      ascending: true,
      descending: true,
    };
  },
  /Duplicate value/,
);

rejectSchema(
  "rejects CLI mappings without the default value",
  (schema) => {
    getParameter(schema, "pixel-sort", "ascending").cli.values = {
      descending: false,
    };
  },
  /Default value has no CLI mapping/,
);

rejectSchema(
  "rejects duplicate CLI option names",
  (schema) => {
    getParameter(schema, "dither", "levels").cli = {
      name: "algorithm",
    };
  },
  /Duplicate value/,
);

rejectSchema(
  "rejects collisions with byte-range CLI options",
  (schema) => {
    getParameter(schema, "swap-blocks", "count").cli = {
      name: "begin",
    };
  },
  /Duplicate value/,
);

rejectSchema(
  "rejects reserved CLI options",
  (schema) => {
    getParameter(schema, "dither", "levels").cli = {
      name: "then",
    };
  },
  /reserved CLI option/,
);

// Native function defaults

rejectSchema(
  "rejects required arguments after default arguments",
  (schema) => {
    getParameter(schema, "dither", "algorithm").functionDefault = true;
  },
  /Required function arguments cannot follow default arguments/,
);

// Conditional constraints

rejectSchema(
  "rejects unknown conditional parameters",
  (schema) => {
    getParameter(schema, "dither", "matrix_size").constraints[0].when = {
      unknown: "ordered",
    };
  },
  /Unknown condition parameter/,
);

rejectSchema(
  "rejects self-referencing constraints",
  (schema) => {
    getParameter(schema, "dither", "matrix_size").constraints[0].when = {
      matrix_size: 4,
    };
  },
  /cannot depend on itself/,
);

rejectSchema(
  "rejects invalid conditional values",
  (schema) => {
    getParameter(schema, "dither", "matrix_size").constraints[0].when = {
      algorithm: "unknown",
    };
  },
  /Invalid value/,
);

rejectSchema(
  "rejects empty conditional allowed values",
  (schema) => {
    getParameter(schema, "dither", "matrix_size").constraints[0].allowedValues =
      [];
  },
  /non-empty allowedValues array/,
);

rejectSchema(
  "rejects duplicate conditional allowed values",
  (schema) => {
    getParameter(schema, "dither", "matrix_size").constraints[0].allowedValues =
      [2, 4, 4];
  },
  /Duplicate value/,
);

rejectSchema(
  "rejects incompatible conditional allowed values",
  (schema) => {
    getParameter(schema, "dither", "matrix_size").constraints[0].allowedValues =
      [2, 4, "8"];
  },
  /Invalid value/,
);

rejectSchema(
  "rejects defaults violating applicable constraints",
  (schema) => {
    getParameter(schema, "dither", "matrix_size").default = 3;
  },
  /Default value violates a conditional constraint/,
);

test("accepts defaults when a conditional constraint does not apply", () => {
  const schema = createSchema();

  getParameter(schema, "dither", "algorithm").default = "atkinson";

  getParameter(schema, "dither", "matrix_size").default = 3;

  assert.doesNotThrow(() => validateSchema(schema));
});
