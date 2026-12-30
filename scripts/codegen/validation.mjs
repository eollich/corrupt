import { isParameterType } from "./types.mjs";
import { parameterNames } from "./naming.mjs";

const IDENTIFIER = /^[A-Za-z_][A-Za-z0-9_]*$/;
const SNAKE_CASE = /^[a-z][a-z0-9]*(?:_[a-z][a-z0-9]*)*$/;
const KEBAB_CASE = /^[a-z][a-z0-9]*(?:-[a-z][a-z0-9]*)*$/;

const NUMERIC_TYPES = new Set(["number", "integer", "uint32", "size"]);

function requireCondition(condition, context, message) {
  if (!condition) {
    throw new Error(`${context}: ${message}`);
  }
}

function isObject(value) {
  return value !== null && typeof value === "object" && !Array.isArray(value);
}

function isNonEmptyString(value) {
  return typeof value === "string" && value.trim().length > 0;
}

function validateKeys(object, allowed, context) {
  for (const key of Object.keys(object)) {
    requireCondition(
      allowed.includes(key),
      context,
      `Unknown property "${key}"`,
    );
  }
}

function validateUnique(values, context) {
  const seen = new Set();

  for (const value of values) {
    requireCondition(!seen.has(value), context, `Duplicate value "${value}"`);

    seen.add(value);
  }
}

export function resolveDefault(parameter, constants) {
  if (!Object.hasOwn(parameter, "default")) {
    return undefined;
  }

  const value = parameter.default;

  if (isObject(value)) {
    validateKeys(value, ["constant"], `Parameter "${parameter.name}" default`);

    requireCondition(
      typeof value.constant === "string" &&
        Object.hasOwn(constants, value.constant),
      `Parameter "${parameter.name}"`,
      `Unknown constant "${value.constant}"`,
    );

    return constants[value.constant];
  }

  return value;
}

export function validateConstants(constants) {
  const context = "Constants";

  requireCondition(isObject(constants), context, "Expected an object");

  for (const [name, value] of Object.entries(constants)) {
    requireCondition(
      /^[A-Z][A-Z0-9_]*$/.test(name),
      context,
      `Invalid constant name "${name}"`,
    );

    requireCondition(
      typeof value === "string" ||
        typeof value === "boolean" ||
        (typeof value === "number" && Number.isFinite(value)),
      context,
      `Invalid value for constant "${name}"`,
    );
  }
}

export function validateEnums(enums) {
  const context = "Enums";

  requireCondition(isObject(enums), context, "Expected an object");

  for (const [name, definition] of Object.entries(enums)) {
    const enumContext = `Enum "${name}"`;

    requireCondition(IDENTIFIER.test(name), enumContext, "Invalid enum name");

    requireCondition(isObject(definition), enumContext, "Expected an object");

    validateKeys(definition, ["values"], enumContext);

    requireCondition(
      isObject(definition.values),
      enumContext,
      "Expected a values object",
    );

    const entries = Object.entries(definition.values);

    requireCondition(
      entries.length > 0,
      enumContext,
      "Enum must contain at least one value",
    );

    for (const [value, member] of entries) {
      requireCondition(
        KEBAB_CASE.test(value),
        enumContext,
        `Invalid serialized value "${value}"`,
      );

      requireCondition(
        typeof member === "string" && IDENTIFIER.test(member),
        enumContext,
        `Invalid C++ enum member "${member}"`,
      );
    }

    validateUnique(Object.values(definition.values), enumContext);
  }
}

export function validateManifest(manifest) {
  const context = "Manifest";

  requireCondition(isObject(manifest), context, "Expected an object");

  validateKeys(manifest, ["version", "effects"], context);

  requireCondition(
    manifest.version === 1,
    context,
    `Unsupported schema version "${manifest.version}"`,
  );

  requireCondition(
    Array.isArray(manifest.effects),
    context,
    "Expected an effects array",
  );

  requireCondition(
    manifest.effects.length > 0,
    context,
    "Expected at least one effect",
  );

  for (const name of manifest.effects) {
    requireCondition(
      typeof name === "string" && KEBAB_CASE.test(name),
      context,
      `Invalid effect name "${name}"`,
    );
  }

  validateUnique(manifest.effects, context);
}

function validateValue(value, parameter, enums, context) {
  let valid = false;

  switch (parameter.type) {
    case "number":
      valid = typeof value === "number" && Number.isFinite(value);
      break;

    case "integer":
      valid =
        Number.isInteger(value) && value >= -2147483648 && value <= 2147483647;
      break;

    case "uint32":
      valid = Number.isInteger(value) && value >= 0 && value <= 4294967295;
      break;

    case "size":
      valid = Number.isSafeInteger(value) && value >= 0 && value <= 4294967295;
      break;

    case "boolean":
      valid = typeof value === "boolean";
      break;

    case "string":
      valid = typeof value === "string";
      break;

    case "enum":
      valid =
        typeof value === "string" &&
        Object.hasOwn(enums[parameter.enum].values, value);
      break;

    case "byte-range":
      valid = value === null;
      break;

    default:
      throw new Error(`${context}: Unsupported type "${parameter.type}"`);
  }

  requireCondition(
    valid,
    context,
    `Invalid value ${JSON.stringify(value)} for type "${parameter.type}"`,
  );
}

function validateBounds(parameter, enums, context) {
  const hasMinimum = Object.hasOwn(parameter, "minimum");
  const hasMaximum = Object.hasOwn(parameter, "maximum");

  if (!hasMinimum && !hasMaximum) {
    return;
  }

  requireCondition(
    NUMERIC_TYPES.has(parameter.type),
    context,
    "Bounds are only supported for numeric parameters",
  );

  if (hasMinimum) {
    validateValue(parameter.minimum, parameter, enums, `${context} minimum`);
  }

  if (hasMaximum) {
    validateValue(parameter.maximum, parameter, enums, `${context} maximum`);
  }

  if (hasMinimum && hasMaximum) {
    requireCondition(
      parameter.minimum <= parameter.maximum,
      context,
      "Minimum must not exceed maximum",
    );
  }
}

function validateBoundedValue(value, parameter, context) {
  if (Object.hasOwn(parameter, "minimum")) {
    requireCondition(
      value >= parameter.minimum,
      context,
      `Value must be at least ${parameter.minimum}`,
    );
  }

  if (Object.hasOwn(parameter, "maximum")) {
    requireCondition(
      value <= parameter.maximum,
      context,
      `Value must not exceed ${parameter.maximum}`,
    );
  }
}

function validateCli(parameter, defaultValue, enums, context) {
  if (!Object.hasOwn(parameter, "cli")) {
    return;
  }

  const cli = parameter.cli;
  const cliContext = `${context} CLI`;

  requireCondition(isObject(cli), cliContext, "Expected an object");

  validateKeys(cli, ["name", "values"], cliContext);

  requireCondition(
    parameter.type !== "byte-range",
    cliContext,
    "Byte ranges use dedicated CLI options",
  );

  if (Object.hasOwn(cli, "name")) {
    requireCondition(
      typeof cli.name === "string" && KEBAB_CASE.test(cli.name),
      cliContext,
      "Invalid CLI option name",
    );
  }

  if (Object.hasOwn(cli, "values")) {
    requireCondition(
      isObject(cli.values),
      cliContext,
      "Expected a values object",
    );

    const entries = Object.entries(cli.values);

    requireCondition(
      entries.length > 0,
      cliContext,
      "Expected at least one mapped value",
    );

    for (const [name, value] of entries) {
      requireCondition(
        KEBAB_CASE.test(name),
        cliContext,
        `Invalid mapped value name "${name}"`,
      );

      validateValue(value, parameter, enums, cliContext);
      validateBoundedValue(value, parameter, cliContext);
    }

    validateUnique(Object.values(cli.values), cliContext);

    requireCondition(
      Object.values(cli.values).includes(defaultValue),
      cliContext,
      "Default value has no CLI mapping",
    );
  }
}

function validateParameter(parameter, constants, enums, context) {
  requireCondition(isObject(parameter), context, "Expected a parameter object");

  validateKeys(
    parameter,
    [
      "name",
      "type",
      "description",
      "default",
      "minimum",
      "maximum",
      "enum",
      "optional",
      "nativeDefault",
      "functionDefault",
      "cli",
      "constraints",
    ],
    context,
  );

  requireCondition(
    typeof parameter.name === "string" && SNAKE_CASE.test(parameter.name),
    context,
    "Invalid parameter name",
  );

  requireCondition(
    parameter.name !== "type" && parameter.name !== "image",
    context,
    `Reserved parameter name "${parameter.name}"`,
  );

  requireCondition(
    typeof parameter.type === "string" && isParameterType(parameter.type),
    context,
    `Unknown parameter type "${parameter.type}"`,
  );

  requireCondition(
    isNonEmptyString(parameter.description),
    context,
    "Expected a description",
  );

  for (const flag of ["optional", "nativeDefault", "functionDefault"]) {
    if (Object.hasOwn(parameter, flag)) {
      requireCondition(
        typeof parameter[flag] === "boolean",
        context,
        `"${flag}" must be a boolean`,
      );
    }
  }

  if (parameter.type === "enum") {
    requireCondition(
      typeof parameter.enum === "string" &&
        Object.hasOwn(enums, parameter.enum),
      context,
      `Unknown enum "${parameter.enum}"`,
    );
  } else {
    requireCondition(
      !Object.hasOwn(parameter, "enum"),
      context,
      "Only enum parameters may reference an enum",
    );
  }

  if (parameter.type === "byte-range") {
    requireCondition(
      parameter.optional === true,
      context,
      "Byte ranges must be optional",
    );

    requireCondition(
      !Object.hasOwn(parameter, "default"),
      context,
      "Byte ranges have an implicit null default",
    );
  } else {
    requireCondition(
      parameter.optional !== true,
      context,
      "Only byte-range parameters may currently be optional",
    );

    requireCondition(
      Object.hasOwn(parameter, "default"),
      context,
      "Missing default value",
    );
  }

  validateBounds(parameter, enums, context);

  const defaultValue = resolveDefault(parameter, constants);

  if (defaultValue !== undefined) {
    validateValue(defaultValue, parameter, enums, `${context} default`);

    validateBoundedValue(defaultValue, parameter, `${context} default`);
  }

  validateCli(parameter, defaultValue, enums, context);
}

function validateConstraints(parameter, parameters, constants, enums, context) {
  if (!Object.hasOwn(parameter, "constraints")) {
    return;
  }

  requireCondition(
    Array.isArray(parameter.constraints) && parameter.constraints.length > 0,
    context,
    "Expected a non-empty constraints array",
  );

  requireCondition(
    parameter.type !== "byte-range",
    context,
    "Byte-range constraints are not supported",
  );

  const parametersByName = new Map(
    parameters.map((entry) => [entry.name, entry]),
  );

  for (const constraint of parameter.constraints) {
    requireCondition(
      isObject(constraint),
      context,
      "Expected a constraint object",
    );

    validateKeys(constraint, ["when", "allowedValues"], context);

    requireCondition(
      isObject(constraint.when) && Object.keys(constraint.when).length > 0,
      context,
      "Expected a non-empty condition object",
    );

    let appliesToDefaults = true;

    for (const [name, value] of Object.entries(constraint.when)) {
      const dependency = parametersByName.get(name);

      requireCondition(
        dependency !== undefined,
        context,
        `Unknown condition parameter "${name}"`,
      );

      requireCondition(
        name !== parameter.name,
        context,
        "A constraint cannot depend on itself",
      );

      requireCondition(
        dependency.type !== "byte-range",
        context,
        "Byte ranges cannot be condition parameters",
      );

      validateValue(value, dependency, enums, context);
      validateBoundedValue(value, dependency, context);

      if (resolveDefault(dependency, constants) !== value) {
        appliesToDefaults = false;
      }
    }

    requireCondition(
      Array.isArray(constraint.allowedValues) &&
        constraint.allowedValues.length > 0,
      context,
      "Expected a non-empty allowedValues array",
    );

    validateUnique(constraint.allowedValues, context);

    for (const value of constraint.allowedValues) {
      validateValue(value, parameter, enums, context);
      validateBoundedValue(value, parameter, context);
    }

    if (appliesToDefaults) {
      requireCondition(
        constraint.allowedValues.includes(resolveDefault(parameter, constants)),
        context,
        "Default value violates a conditional constraint",
      );
    }
  }
}

export function validateEffect(effect, constants, enums) {
  requireCondition(isObject(effect), "Effect", "Expected an object");

  const context = `Effect "${effect.name}"`;

  validateKeys(
    effect,
    [
      "name",
      "description",
      "representation",
      "category",
      "config",
      "function",
      "binding",
      "parameters",
    ],
    context,
  );

  requireCondition(
    typeof effect.name === "string" && KEBAB_CASE.test(effect.name),
    context,
    "Invalid effect name",
  );

  requireCondition(
    effect.name !== "decode" && effect.name !== "encode",
    context,
    "Reserved effect name",
  );

  requireCondition(
    isNonEmptyString(effect.description),
    context,
    "Expected a description",
  );

  requireCondition(
    effect.representation === "decoded" || effect.representation === "encoded",
    context,
    "Invalid representation",
  );

  const categories =
    effect.representation === "decoded" ? ["decoded"] : ["raw", "jpeg"];

  requireCondition(
    categories.includes(effect.category),
    context,
    "Category does not match representation",
  );

  for (const key of ["config", "function", "binding"]) {
    requireCondition(
      typeof effect[key] === "string" && IDENTIFIER.test(effect[key]),
      context,
      `Invalid "${key}" identifier`,
    );
  }

  requireCondition(
    Array.isArray(effect.parameters),
    context,
    "Expected a parameters array",
  );

  for (const [index, parameter] of effect.parameters.entries()) {
    validateParameter(
      parameter,
      constants,
      enums,
      `${context} parameter ${index}`,
    );
  }

  const names = effect.parameters.map(parameterNames);

  validateUnique(
    names.map((name) => name.cpp),
    `${context} C++ parameters`,
  );

  validateUnique(
    names.map((name) => name.typescript),
    `${context} TypeScript parameters`,
  );

  const cliOptions = effect.parameters.flatMap((parameter) =>
    parameter.type === "byte-range"
      ? ["--begin", "--end"]
      : [parameterNames(parameter).cli],
  );

  requireCondition(
    !cliOptions.includes("--then"),
    context,
    '"--then" is a reserved CLI option',
  );

  validateUnique(cliOptions, `${context} CLI options`);

  let encounteredFunctionDefault = false;

  for (const parameter of effect.parameters) {
    if (parameter.functionDefault === true) {
      encounteredFunctionDefault = true;
    } else {
      requireCondition(
        !encounteredFunctionDefault,
        context,
        "Required function arguments cannot follow default arguments",
      );
    }

    validateConstraints(
      parameter,
      effect.parameters,
      constants,
      enums,
      `${context} parameter "${parameter.name}"`,
    );
  }
}

export function validateSchema(schema) {
  requireCondition(isObject(schema), "Schema", "Expected an object");

  validateKeys(schema, ["constants", "enums", "manifest", "effects"], "Schema");

  const { constants, enums, manifest, effects } = schema;

  validateConstants(constants);
  validateEnums(enums);
  validateManifest(manifest);

  requireCondition(
    Array.isArray(effects),
    "Schema",
    "Expected an effects array",
  );

  requireCondition(
    effects.length === manifest.effects.length,
    "Schema",
    "Effect count does not match manifest",
  );

  for (const [index, effect] of effects.entries()) {
    validateEffect(effect, constants, enums);

    requireCondition(
      effect.name === manifest.effects[index],
      "Schema",
      `Expected effect "${manifest.effects[index]}", received "${effect.name}"`,
    );
  }

  for (const key of ["name", "config", "function", "binding"]) {
    validateUnique(
      effects.map((effect) => effect[key]),
      `Schema effect ${key}s`,
    );
  }
}
