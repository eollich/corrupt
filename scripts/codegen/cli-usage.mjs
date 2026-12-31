import { parameterNames } from "./naming.mjs";
import { resolveDefault } from "./validation.mjs";
import { generatedSource } from "./files.mjs";
import { cppString } from "./cpp-values.mjs";

const CATEGORIES = [
  {
    name: "decoded",
    title: "Decoded effects",
  },
  {
    name: "raw",
    title: "Raw encoded effects",
  },
  {
    name: "jpeg",
    title: "JPEG-aware encoded effects",
  },
];

function formatValue(value) {
  if (typeof value === "string") {
    return JSON.stringify(value);
  }

  return String(value);
}

function getCliDefault(parameter, schema) {
  const value = resolveDefault(parameter, schema.constants);

  if (parameter.cli?.values) {
    const entry = Object.entries(parameter.cli.values).find(
      ([, mappedValue]) => mappedValue === value,
    );

    if (!entry) {
      throw new Error(`No CLI mapping for default of "${parameter.name}"`);
    }

    return entry[0];
  }

  return value;
}

function getValuePlaceholder(parameter, schema) {
  if (parameter.cli?.values) {
    return Object.keys(parameter.cli.values).join("|");
  }

  switch (parameter.type) {
    case "number":
      return "number";

    case "integer":
      return "integer";

    case "uint32":
    case "size":
      return "unsigned integer";

    case "boolean":
      return "true|false";

    case "string":
      return "string";

    case "enum":
      return Object.keys(schema.enums[parameter.enum].values).join("|");

    default:
      throw new Error(`Unsupported CLI usage type: ${parameter.type}`);
  }
}

function formatBounds(parameter) {
  const { minimum, maximum } = parameter;

  if (minimum !== undefined && maximum !== undefined) {
    return `Range: ${minimum}-${maximum}.`;
  }

  if (minimum !== undefined) {
    return `Minimum: ${minimum}.`;
  }

  if (maximum !== undefined) {
    return `Maximum: ${maximum}.`;
  }

  return null;
}

function formatConditionValue(parameter, value) {
  if (parameter.cli?.values) {
    const entry = Object.entries(parameter.cli.values).find(
      ([, mappedValue]) => mappedValue === value,
    );

    if (entry) {
      return entry[0];
    }
  }

  return String(value);
}

function formatConstraints(parameter, effect) {
  return (parameter.constraints ?? []).map((constraint) => {
    const conditions = Object.entries(constraint.when).map(([name, value]) => {
      const dependency = effect.parameters.find(
        (parameter) => parameter.name === name,
      );

      const option = parameterNames(dependency).cli;

      return `${option} ` + formatConditionValue(dependency, value);
    });

    const allowed = constraint.allowedValues
      .map((value) => formatConditionValue(parameter, value))
      .join(", ");

    return `Allowed values when ${conditions.join(" and ")}: ` + `${allowed}.`;
  });
}

function formatParameter(parameter, effect, schema) {
  if (parameter.type === "byte-range") {
    return [
      "    --begin <unsigned integer> --end <unsigned integer>",
      `      ${parameter.description}`,
      "      Both options must be supplied together.",
      "      Begin is inclusive; end is exclusive.",
      "      Default: entire encoded image.",
    ];
  }

  const option = parameterNames(parameter).cli;

  const placeholder = getValuePlaceholder(parameter, schema);

  const defaultValue = getCliDefault(parameter, schema);

  const bounds = formatBounds(parameter);

  const constraints = formatConstraints(parameter, effect);

  return [
    `    ${option} <${placeholder}>`,
    `      ${parameter.description}`,
    `      Default: ${formatValue(defaultValue)}.`,
    ...(bounds ? [`      ${bounds}`] : []),
    ...constraints.map((constraint) => `      ${constraint}`),
  ];
}

function formatEffect(effect, schema) {
  const parameters = effect.parameters.flatMap((parameter) =>
    formatParameter(parameter, effect, schema),
  );

  return [`  ${effect.name}`, `    ${effect.description}`, ...parameters];
}

export function formatCliUsage(schema) {
  const sections = [];

  for (const category of CATEGORIES) {
    const effects = schema.effects.filter(
      (effect) => effect.category === category.name,
    );

    if (effects.length === 0) {
      continue;
    }

    const lines = [`${category.title}:`, ""];

    for (const effect of effects) {
      lines.push(...formatEffect(effect, schema), "");
    }

    sections.push(lines.join("\n").trimEnd());
  }

  return `${sections.join("\n\n")}\n`;
}

export function generateCliUsage(schema) {
  const usage = formatCliUsage(schema);

  const literals = usage
    .split("\n")
    .slice(0, -1)
    .map((line) => `    ${cppString(`${line}\n`)}`);

  return generatedSource(["std::cout <<", ...literals, ";"].join("\n"));
}
