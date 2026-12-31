import { cppType } from "./types.mjs";
import { resolveDefault } from "./validation.mjs";
import { generatedSource } from "./files.mjs";

function cppDefault(parameter, schema) {
  if (parameter.type === "byte-range") {
    return "std::nullopt";
  }

  const value = resolveDefault(parameter, schema.constants);

  switch (parameter.type) {
    case "enum": {
      const member = schema.enums[parameter.enum].values[value];

      return `${parameter.enum}::${member}`;
    }

    case "boolean":
      return value ? "true" : "false";

    case "number":
      return Number.isInteger(value) ? `${value}.0` : String(value);

    case "integer":
    case "uint32":
    case "size":
      return String(value);

    case "string":
      return JSON.stringify(value);

    default:
      throw new Error(`Unsupported C++ default type: ${parameter.type}`);
  }
}

function generateEnum(name, definition) {
  const members = Object.values(definition.values)
    .map((member) => `  ${member}`)
    .join(",\n");

  return [`enum class ${name} {`, members, "};"].join("\n");
}

function generateEnums(schema) {
  const declarations = Object.entries(schema.enums)
    .map(([name, definition]) => generateEnum(name, definition))
    .join("\n\n");

  return generatedSource(
    [
      "#pragma once",
      "",
      "namespace corrupt {",
      "",
      declarations,
      "",
      "} // namespace corrupt",
    ].join("\n"),
  );
}

function generateFunctionParameter(parameter, schema) {
  const declaration = `${cppType(parameter)} ${parameter.name}`;

  if (parameter.functionDefault === true) {
    return `${declaration} = ${cppDefault(parameter, schema)}`;
  }

  return declaration;
}

function generateFunction(effect, schema) {
  const imageType =
    effect.representation === "decoded" ? "Image" : "EncodedImage";

  const parameters = [
    `${imageType} &image`,
    ...effect.parameters.map((parameter) =>
      generateFunctionParameter(parameter, schema),
    ),
  ];

  const declaration = `void ${effect.function}(${parameters.join(", ")});`;

  if (declaration.length <= 80) {
    return declaration;
  }

  return [
    `void ${effect.function}(`,
    parameters.map((parameter) => `    ${parameter}`).join(",\n"),
    ");",
  ].join("\n");
}

function generateFunctions(effects, schema) {
  return generatedSource(
    effects.map((effect) => generateFunction(effect, schema)).join("\n\n"),
  );
}

function generateConfigMember(parameter, schema) {
  const declaration = `${cppType(parameter)} ${parameter.name}`;

  if (parameter.nativeDefault === true) {
    return `  ${declaration} = ${cppDefault(parameter, schema)};`;
  }

  return `  ${declaration};`;
}

function generateConfig(effect, schema) {
  if (effect.parameters.length === 0) {
    return `struct ${effect.config} {};`;
  }

  const members = effect.parameters
    .map((parameter) => generateConfigMember(parameter, schema))
    .join("\n");

  return [`struct ${effect.config} {`, members, "};"].join("\n");
}

function generateConfigs(effects, schema) {
  return generatedSource(
    effects.map((effect) => generateConfig(effect, schema)).join("\n\n"),
  );
}

function generateVariant(name, effects) {
  const alternatives = effects
    .map((effect) => `    ${effect.config}`)
    .join(",\n");

  return generatedSource(
    [`using ${name} = std::variant<`, alternatives, ">;"].join("\n"),
  );
}

function generateDispatchBranch(effect, index) {
  const condition = `std::is_same_v<T, ${effect.config}>`;

  const argumentsList = [
    "image",
    ...effect.parameters.map((parameter) => `config.${parameter.name}`),
  ];

  const invocation = `${effect.function}(${argumentsList.join(", ")});`;

  const prefix = index === 0 ? "if constexpr" : "else if constexpr";

  return [`${prefix} (${condition}) {`, `  ${invocation}`, "}"].join("\n");
}

function generateDispatch(effects) {
  const branches = effects.map((effect, index) =>
    generateDispatchBranch(effect, index),
  );

  return generatedSource(branches.join(" "));
}

export function generateCpp(schema) {
  const decodedEffects = schema.effects.filter(
    (effect) => effect.representation === "decoded",
  );

  const encodedEffects = schema.effects.filter(
    (effect) => effect.representation === "encoded",
  );

  const rawEffects = encodedEffects.filter(
    (effect) => effect.category === "raw",
  );

  const jpegEffects = encodedEffects.filter(
    (effect) => effect.category === "jpeg",
  );

  return new Map([
    ["include/generated/effect_enums.h", generateEnums(schema)],
    [
      "include/generated/decoded_functions.inc",
      generateFunctions(decodedEffects, schema),
    ],
    [
      "include/generated/encoded_functions.inc",
      generateFunctions(rawEffects, schema),
    ],
    [
      "include/generated/jpeg_functions.inc",
      generateFunctions(jpegEffects, schema),
    ],
    [
      "include/generated/decoded_configs.inc",
      generateConfigs(decodedEffects, schema),
    ],
    [
      "include/generated/encoded_configs.inc",
      generateConfigs(encodedEffects, schema),
    ],
    [
      "include/generated/decoded_variant.inc",
      generateVariant("Effect", decodedEffects),
    ],
    [
      "include/generated/encoded_variant.inc",
      generateVariant("EncodedEffect", encodedEffects),
    ],
    ["src/generated/decoded_dispatch.inc", generateDispatch(decodedEffects)],
    ["src/generated/encoded_dispatch.inc", generateDispatch(encodedEffects)],
  ]);
}
