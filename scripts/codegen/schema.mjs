import { readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

import { validateManifest, validateSchema } from "./validation.mjs";

const DEFAULT_SCHEMA_DIRECTORY = fileURLToPath(
  new URL("../../schema/", import.meta.url),
);

function readJson(path) {
  try {
    return JSON.parse(readFileSync(path, "utf8"));
  } catch (error) {
    throw new Error(`Failed to read schema file "${path}": ${error.message}`, {
      cause: error,
    });
  }
}

function validateEffectFiles(directory, manifest) {
  const expected = new Set(manifest.effects.map((name) => `${name}.json`));

  const actual = new Set(
    readdirSync(directory, { withFileTypes: true })
      .filter((entry) => entry.isFile() && entry.name.endsWith(".json"))
      .map((entry) => entry.name),
  );

  for (const filename of expected) {
    if (!actual.has(filename)) {
      throw new Error(`Missing effect schema "${filename}"`);
    }
  }

  for (const filename of actual) {
    if (!expected.has(filename)) {
      throw new Error(`Unregistered effect schema "${filename}"`);
    }
  }
}

export function loadSchema(directory = DEFAULT_SCHEMA_DIRECTORY) {
  const constants = readJson(join(directory, "constants.json"));

  const enums = readJson(join(directory, "enums.json"));

  const manifest = readJson(join(directory, "manifest.json"));

  validateManifest(manifest);

  const effectsDirectory = join(directory, "effects");

  validateEffectFiles(effectsDirectory, manifest);

  const effects = manifest.effects.map((name) =>
    readJson(join(effectsDirectory, `${name}.json`)),
  );

  const schema = {
    constants,
    enums,
    manifest,
    effects,
  };

  validateSchema(schema);

  return schema;
}
