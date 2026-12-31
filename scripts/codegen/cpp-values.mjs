import { resolveDefault } from "./validation.mjs";

export function cppString(value) {
  return `"${value
    .replaceAll("\\", "\\\\")
    .replaceAll('"', '\\"')
    .replaceAll("\n", "\\n")
    .replaceAll("\r", "\\r")
    .replaceAll("\t", "\\t")}"`;
}

export function cppValue(parameter, value, schema) {
  switch (parameter.type) {
    case "byte-range":
      return "std::nullopt";

    case "enum": {
      const member = schema.enums[parameter.enum].values[value];

      return `${parameter.enum}::${member}`;
    }

    case "boolean":
      return value ? "true" : "false";

    case "number": {
      const literal = String(value);

      return Number.isInteger(value) && !literal.includes("e")
        ? `${literal}.0`
        : literal;
    }

    case "integer":
    case "uint32":
    case "size":
      return String(value);

    case "string":
      return cppString(value);

    default:
      throw new Error(`Unsupported C++ value type: ${parameter.type}`);
  }
}

export function cppDefault(parameter, schema) {
  const value = resolveDefault(parameter, schema.constants);

  return cppValue(parameter, value, schema);
}
