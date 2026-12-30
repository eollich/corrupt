export function toCamelCase(name) {
  return name.replace(/_([a-z])/g, (_, character) => character.toUpperCase());
}

export function toKebabCase(name) {
  return name.replaceAll("_", "-");
}

export function parameterNames(parameter) {
  return {
    cpp: parameter.name,
    typescript: toCamelCase(parameter.name),
    cli: `--${parameter.cli?.name ?? toKebabCase(parameter.name)}`,
  };
}
