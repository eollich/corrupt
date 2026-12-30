const PARAMETER_TYPES = Object.freeze({
  number: {
    cpp: "double",
    typescript: "number",
    cli: "number",
  },
  integer: {
    cpp: "int",
    typescript: "number",
    cli: "integer",
  },
  uint32: {
    cpp: "std::uint32_t",
    typescript: "number",
    cli: "integer",
  },
  size: {
    cpp: "std::size_t",
    typescript: "number",
    cli: "integer",
  },
  boolean: {
    cpp: "bool",
    typescript: "boolean",
    cli: "boolean",
  },
  string: {
    cpp: "std::string",
    typescript: "string",
    cli: "string",
  },
  enum: {
    cpp: null,
    typescript: null,
    cli: "enum",
  },
  "byte-range": {
    cpp: "std::optional<ByteRange>",
    typescript: "ByteRange",
    cli: null,
  },
});

export function isParameterType(type) {
  return Object.hasOwn(PARAMETER_TYPES, type);
}

export function getParameterType(type) {
  if (!isParameterType(type)) {
    throw new Error(`Unknown parameter type: ${type}`);
  }

  return PARAMETER_TYPES[type];
}

export function cppType(parameter) {
  const type = getParameterType(parameter.type);

  if (parameter.type === "enum") {
    return parameter.enum;
  }

  return type.cpp;
}

export function typescriptType(parameter) {
  const type = getParameterType(parameter.type);

  if (parameter.type === "enum") {
    return parameter.enum;
  }

  return type.typescript;
}

export function wasmTypescriptType(parameter) {
  if (parameter.type === "enum") {
    return `Wasm${parameter.enum}`;
  }

  if (parameter.type === "byte-range") {
    return "ByteRange | null | undefined";
  }

  return typescriptType(parameter);
}

export function cliType(parameter) {
  if (parameter.cli?.values) {
    return Object.keys(parameter.cli.values).join("|");
  }

  return getParameterType(parameter.type).cli;
}
