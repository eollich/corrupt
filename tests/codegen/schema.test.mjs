import assert from "node:assert/strict";
import { test } from "node:test";

import {
  cpSync,
  mkdtempSync,
  readFileSync,
  writeFileSync,
  rmSync,
} from "node:fs";

import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

import { loadSchema } from "../../scripts/codegen/schema.mjs";

const SCHEMA_DIRECTORY = fileURLToPath(
  new URL("../../schema/", import.meta.url),
);

function createTemporarySchema(t) {
  const directory = mkdtempSync(join(tmpdir(), "corrupt-schema-"));

  t.after(() => {
    rmSync(directory, {
      recursive: true,
      force: true,
    });
  });

  cpSync(SCHEMA_DIRECTORY, directory, {
    recursive: true,
  });

  return directory;
}

function modifyJson(path, modify) {
  const value = JSON.parse(readFileSync(path, "utf8"));

  modify(value);

  writeFileSync(path, JSON.stringify(value, null, 2), "utf8");
}

test("loads the canonical schema", () => {
  const schema = loadSchema();

  assert.equal(schema.manifest.version, 1);
  assert.equal(schema.constants.DEFAULT_SEED, 58);

  assert.ok(schema.enums.ScanlineDirection);
  assert.ok(schema.enums.DitherAlgorithm);
});

test("loads all current effect definitions", () => {
  const schema = loadSchema();

  const expected = [
    "invert",
    "flip-bits",
    "shift-rb",
    "scanlines",
    "pixel-sort",
    "dither",
    "flip-encoded-bits",
    "replace-bytes",
    "swap-blocks",
    "duplicate-blocks",
    "delete-blocks",
    "flip-jpeg-bits",
    "replace-jpeg-bytes",
  ];

  for (const name of expected) {
    assert.ok(
      schema.effects.some((effect) => effect.name === name),
      `Missing effect: ${name}`,
    );
  }
});

test("preserves manifest ordering", () => {
  const schema = loadSchema();

  assert.deepEqual(
    schema.effects.map((effect) => effect.name),
    schema.manifest.effects,
  );
});

test("loads schemas from a custom directory", (t) => {
  const directory = createTemporarySchema(t);

  assert.deepEqual(loadSchema(directory), loadSchema());
});

test("returns independent schema objects", () => {
  const first = loadSchema();
  const second = loadSchema();

  first.constants.DEFAULT_SEED = 123;

  assert.equal(second.constants.DEFAULT_SEED, 58);
});

test("rejects missing effect schema files", (t) => {
  const directory = createTemporarySchema(t);

  rmSync(join(directory, "effects", "invert.json"));

  assert.throws(
    () => loadSchema(directory),
    /Missing effect schema "invert.json"/,
  );
});

test("rejects unregistered effect schema files", (t) => {
  const directory = createTemporarySchema(t);

  writeFileSync(join(directory, "effects", "unknown.json"), "{}");

  assert.throws(
    () => loadSchema(directory),
    /Unregistered effect schema "unknown.json"/,
  );
});

test("ignores non-JSON files in the effects directory", (t) => {
  const directory = createTemporarySchema(t);

  writeFileSync(
    join(directory, "effects", "README.md"),
    "# Effect definitions\n",
  );

  assert.doesNotThrow(() => loadSchema(directory));
});

test("rejects malformed JSON", (t) => {
  const directory = createTemporarySchema(t);

  writeFileSync(join(directory, "effects", "invert.json"), "{ invalid json");

  assert.throws(() => loadSchema(directory), /Failed to read schema file/);
});

for (const filename of ["constants.json", "enums.json", "manifest.json"]) {
  test(`rejects missing ${filename}`, (t) => {
    const directory = createTemporarySchema(t);

    rmSync(join(directory, filename));

    assert.throws(() => loadSchema(directory), /Failed to read schema file/);
  });
}

test("rejects duplicate manifest entries", (t) => {
  const directory = createTemporarySchema(t);

  modifyJson(join(directory, "manifest.json"), (manifest) => {
    manifest.effects.push("invert");
  });

  assert.throws(() => loadSchema(directory), /Duplicate value/);
});

test("rejects effect names inconsistent with filenames", (t) => {
  const directory = createTemporarySchema(t);

  modifyJson(join(directory, "effects", "invert.json"), (effect) => {
    effect.name = "different-effect";
  });

  assert.throws(() => loadSchema(directory), /Expected effect "invert"/);
});

test("rejects invalid effect definitions during loading", (t) => {
  const directory = createTemporarySchema(t);

  modifyJson(join(directory, "effects", "dither.json"), (effect) => {
    effect.parameters.find((parameter) => parameter.name === "levels").default =
      0;
  });

  assert.throws(() => loadSchema(directory), /Value must be at least 2/);
});

test("supports explicit manifest ordering", (t) => {
  const directory = createTemporarySchema(t);

  modifyJson(join(directory, "manifest.json"), (manifest) => {
    manifest.effects.reverse();
  });

  const schema = loadSchema(directory);

  assert.deepEqual(
    schema.effects.map((effect) => effect.name),
    schema.manifest.effects,
  );

  assert.equal(schema.effects.at(-1).name, "invert");
});
