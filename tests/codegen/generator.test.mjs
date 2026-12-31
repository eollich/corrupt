import assert from "node:assert/strict";
import { test } from "node:test";

import {
  cpSync,
  mkdtempSync,
  readFileSync,
  writeFileSync,
  rmSync,
} from "node:fs";

import { spawnSync } from "node:child_process";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT_DIRECTORY = fileURLToPath(new URL("../../", import.meta.url));

function createTemporaryRepository(t) {
  const directory = mkdtempSync(join(tmpdir(), "corrupt-generator-"));

  t.after(() => {
    rmSync(directory, {
      recursive: true,
      force: true,
    });
  });

  cpSync(join(ROOT_DIRECTORY, "schema"), join(directory, "schema"), {
    recursive: true,
  });

  cpSync(join(ROOT_DIRECTORY, "scripts"), join(directory, "scripts"), {
    recursive: true,
  });

  return directory;
}

function runGenerator(directory, args = [], cwd = directory) {
  const result = spawnSync(
    process.execPath,
    [join(directory, "scripts", "generate.mjs"), ...args],
    {
      cwd,
      encoding: "utf8",
      timeout: 10000,
    },
  );

  if (result.error) {
    throw result.error;
  }

  return result;
}

function assertSuccess(result) {
  assert.equal(result.status, 0, result.stderr || result.stdout);
}

test("generator loads and validates the schema", (t) => {
  const directory = createTemporaryRepository(t);

  const result = runGenerator(directory);

  assertSuccess(result);

  assert.match(result.stdout, /Loaded schema v1:/);

  assert.match(result.stdout, /Generation complete:/);
});

test("generator check succeeds after generation", (t) => {
  const directory = createTemporaryRepository(t);

  assertSuccess(runGenerator(directory));

  const result = runGenerator(directory, ["--check"]);

  assertSuccess(result);

  assert.match(result.stdout, /Generated files are up to date/);
});

test("repeated generation produces no additional writes", (t) => {
  const directory = createTemporaryRepository(t);

  assertSuccess(runGenerator(directory));

  const result = runGenerator(directory);

  assertSuccess(result);

  assert.match(result.stdout, /0 created, 0 updated/);
});

test("generator works from another working directory", (t) => {
  const directory = createTemporaryRepository(t);

  const result = runGenerator(directory, [], tmpdir());

  assertSuccess(result);

  assert.match(result.stdout, /Generation complete:/);
});

test("generator rejects unknown arguments", (t) => {
  const directory = createTemporaryRepository(t);

  const result = runGenerator(directory, ["--unknown"]);

  assert.equal(result.status, 1);

  assert.match(result.stderr, /Unknown argument: --unknown/);
});

test("generator rejects duplicate check arguments", (t) => {
  const directory = createTemporaryRepository(t);

  const result = runGenerator(directory, ["--check", "--check"]);

  assert.equal(result.status, 1);

  assert.match(result.stderr, /Duplicate argument: --check/);
});

test("generator rejects invalid schemas", (t) => {
  const directory = createTemporaryRepository(t);

  const path = join(directory, "schema", "effects", "dither.json");

  const effect = JSON.parse(readFileSync(path, "utf8"));

  effect.parameters.find((parameter) => parameter.name === "levels").default =
    0;

  writeFileSync(path, JSON.stringify(effect, null, 2));

  const result = runGenerator(directory);

  assert.equal(result.status, 1);

  assert.match(result.stderr, /Generation failed:/);

  assert.match(result.stderr, /Value must be at least 2/);
});

test("check mode rejects invalid schemas", (t) => {
  const directory = createTemporaryRepository(t);

  writeFileSync(
    join(directory, "schema", "manifest.json"),
    JSON.stringify({
      version: 999,
      effects: ["invert"],
    }),
  );

  const result = runGenerator(directory, ["--check"]);

  assert.equal(result.status, 1);

  assert.match(result.stderr, /Unsupported schema version/);
});

test("generator recovers after correcting an invalid schema", (t) => {
  const directory = createTemporaryRepository(t);

  const path = join(directory, "schema", "effects", "invert.json");

  const original = readFileSync(path, "utf8");

  writeFileSync(path, "{ invalid json");

  const failed = runGenerator(directory);

  assert.equal(failed.status, 1);

  writeFileSync(path, original);

  const recovered = runGenerator(directory);

  assertSuccess(recovered);

  assert.match(recovered.stdout, /Generation complete:/);
});

test("check mode rejects missing generated files", (t) => {
  const directory = createTemporaryRepository(t);

  const result = runGenerator(directory, ["--check"]);

  assert.equal(result.status, 1);

  assert.match(result.stderr, /Missing: include\/generated\/effect_enums\.h/);

  assert.match(result.stderr, /Generated files are out of date/);
});

test("check mode rejects stale generated files", (t) => {
  const directory = createTemporaryRepository(t);

  assertSuccess(runGenerator(directory));

  const path = join(directory, "include", "generated", "effect_enums.h");

  writeFileSync(path, "// Modified manually\n");

  const result = runGenerator(directory, ["--check"]);

  assert.equal(result.status, 1);

  assert.match(result.stderr, /Stale: include\/generated\/effect_enums\.h/);

  assert.equal(readFileSync(path, "utf8"), "// Modified manually\n");
});

test("generation restores stale generated files", (t) => {
  const directory = createTemporaryRepository(t);

  assertSuccess(runGenerator(directory));

  const path = join(directory, "include", "generated", "effect_enums.h");

  const original = readFileSync(path, "utf8");

  writeFileSync(path, "// Modified manually\n");

  const result = runGenerator(directory);

  assertSuccess(result);

  assert.match(result.stdout, /Updated: include\/generated\/effect_enums\.h/);

  assert.equal(readFileSync(path, "utf8"), original);

  assertSuccess(runGenerator(directory, ["--check"]));
});
