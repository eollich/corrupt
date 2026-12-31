import { cppType } from "./types.mjs";
import { parameterNames } from "./naming.mjs";
import { generateCliUsage } from "./cli-usage.mjs";
import { resolveDefault } from "./validation.mjs";
import { generatedSource } from "./files.mjs";

import { cppDefault, cppValue, cppString } from "./cpp-values.mjs";

const ENUM_PARSER_NAMES = {
  ScanlineDirection: "parse_direction",
  DitherAlgorithm: "parse_dither_algorithm",
};

function enumParserName(name) {
  if (Object.hasOwn(ENUM_PARSER_NAMES, name)) {
    return ENUM_PARSER_NAMES[name];
  }

  const snakeCase = name.replace(/([a-z0-9])([A-Z])/g, "$1_$2").toLowerCase();

  return `parse_${snakeCase}`;
}

function mappedParserName(effect, parameter) {
  const effectName = effect.name.replaceAll("-", "_");

  return `parse_${effectName}_${parameter.name}`;
}

function generateValueParser(name, returnType, values, errorMessage) {
  const branches = values.map(([key, value]) =>
    [`  if (value == ${cppString(key)}) {`, `    return ${value};`, "  }"].join(
      "\n",
    ),
  );

  return [
    `${returnType} ${name}(std::string_view value) {`,
    ...branches,
    "",
    `  throw std::invalid_argument(${cppString(errorMessage)} + std::string(value));`,
    "}",
  ].join("\n");
}

function generateEnumParser(name, definition) {
  const values = Object.entries(definition.values).map(([key, member]) => [
    key,
    `${name}::${member}`,
  ]);

  const errorMessages = {
    ScanlineDirection: "Invalid direction ",
    DitherAlgorithm: "Invalid dithering algorithm: ",
  };

  const errorMessage = Object.hasOwn(errorMessages, name)
    ? errorMessages[name]
    : `Invalid ${name}: `;

  return generateValueParser(enumParserName(name), name, values, errorMessage);
}

function generateMappedParser(effect, parameter, schema) {
  const values = Object.entries(parameter.cli.values).map(([key, value]) => [
    key,
    cppValue(parameter, value, schema),
  ]);

  const option = parameterNames(parameter).cli;

  const errorMessage =
    effect.name === "pixel-sort" && parameter.name === "ascending"
      ? "Invalid sort order: "
      : `Invalid ${option}: `;

  return generateValueParser(
    mappedParserName(effect, parameter),
    cppType(parameter),
    values,
    errorMessage,
  );
}

function generateValueParsers(schema) {
  const parsers = Object.entries(schema.enums).map(([name, definition]) =>
    generateEnumParser(name, definition),
  );

  for (const effect of schema.effects) {
    for (const parameter of effect.parameters) {
      if (parameter.cli?.values) {
        parsers.push(generateMappedParser(effect, parameter, schema));
      }
    }
  }

  return generatedSource(parsers.join("\n\n"));
}

function getMappedDefault(parameter, schema) {
  const defaultValue = resolveDefault(parameter, schema.constants);

  const entry = Object.entries(parameter.cli.values).find(
    ([, value]) => value === defaultValue,
  );

  if (!entry) {
    throw new Error(`No CLI mapping for default of "${parameter.name}"`);
  }

  return entry[0];
}

function generateParameterParser(effect, parameter, schema) {
  const option = cppString(parameterNames(parameter).cli);

  if (parameter.cli?.values) {
    const defaultValue = cppString(getMappedDefault(parameter, schema));

    const parser = mappedParserName(effect, parameter);

    return `${parser}(` + `get_string(args, ${option}, ${defaultValue}))`;
  }

  switch (parameter.type) {
    case "number":
    case "integer":
    case "uint32":
    case "size":
      return (
        `get_number<${cppType(parameter)}>(` +
        `args, ${option}, ${cppDefault(parameter, schema)})`
      );

    case "boolean": {
      const defaultValue = cppString(
        String(resolveDefault(parameter, schema.constants)),
      );

      return `parse_bool(` + `get_string(args, ${option}, ${defaultValue}))`;
    }

    case "enum": {
      const defaultValue = cppString(
        resolveDefault(parameter, schema.constants),
      );

      return (
        `${enumParserName(parameter.enum)}(` +
        `get_string(args, ${option}, ${defaultValue}))`
      );
    }

    case "string":
      return (
        `std::string(get_string(` +
        `args, ${option}, ${cppDefault(parameter, schema)}))`
      );

    case "byte-range":
      return "parse_range(args)";

    default:
      throw new Error(`Unsupported CLI parameter type: ${parameter.type}`);
  }
}

function generateEffectParser(effect, schema) {
  const members = effect.parameters.map((parameter) => {
    const parser = generateParameterParser(effect, parameter, schema);

    return `      .${parameter.name} = ${parser},`;
  });

  const declaration =
    members.length === 0
      ? [`  ${effect.config} effect{};`]
      : [`  ${effect.config} effect{`, ...members, "  };"];

  return [
    `if (name == ${cppString(effect.name)}) {`,
    ...declaration,
    "",
    "  validate_options(name, args);",
    "  return effect;",
    "}",
  ].join("\n");
}

function generateEffectParsers(effects, schema) {
  return generatedSource(
    effects.map((effect) => generateEffectParser(effect, schema)).join("\n\n"),
  );
}

function generateClassification(effects) {
  const conditions = effects.map(
    (effect) => `    name == ${cppString(effect.name)}`,
  );

  return generatedSource(
    [
      "bool is_encoded_effect(std::string_view name) {",
      ...(conditions.length === 0
        ? ["  return false;"]
        : ["  return", `${conditions.join(" ||\n")};`]),
      "}",
    ].join("\n"),
  );
}

export function generateCli(schema) {
  const decodedEffects = schema.effects.filter(
    (effect) => effect.representation === "decoded",
  );

  const encodedEffects = schema.effects.filter(
    (effect) => effect.representation === "encoded",
  );

  return new Map([
    ["src/generated/cli_value_parsers.inc", generateValueParsers(schema)],
    [
      "src/generated/cli_decoded_effects.inc",
      generateEffectParsers(decodedEffects, schema),
    ],
    [
      "src/generated/cli_encoded_effects.inc",
      generateEffectParsers(encodedEffects, schema),
    ],
    [
      "src/generated/cli_classification.inc",
      generateClassification(encodedEffects),
    ],
    ["src/generated/cli_usage.inc", generateCliUsage(schema)],
  ]);
}
