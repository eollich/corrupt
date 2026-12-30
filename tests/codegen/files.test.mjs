import assert from "node:assert/strict";
import { test } from "node:test";

import {
  existsSync,
  mkdtempSync,
  readFileSync,
  writeFileSync,
  statSync,
  utimesSync,
  rmSync,
} from "node:fs";

import { tmpdir } from "node:os";
import { join, resolve } from "node:path";

import {
  GENERATED_HEADER,
  generatedSource,
  collectGeneratedFiles,
  processGeneratedFiles,
  hasGeneratedFileChanges,
} from "../../scripts/codegen/files.mjs";

function createTemporaryDirectory(t) {
  const directory = mkdtempSync(join(tmpdir(), "corrupt-codegen-"));

  t.after(() => {
    rmSync(directory, {
      recursive: true,
      force: true,
    });
  });

  return directory;
}

function exampleFiles() {
  return new Map([
    [
      "generated/example.h",
      generatedSource("enum class Example { First, Second };"),
    ],
  ]);
}

// Source formatting

test("adds a generated source header", () => {
  assert.equal(
    generatedSource("int example;"),
    `${GENERATED_HEADER}\n\nint example;\n`,
  );
});

test("normalizes trailing whitespace", () => {
  assert.equal(
    generatedSource("int example;  \n\n"),
    `${GENERATED_HEADER}\n\nint example;\n`,
  );
});

test("preserves internal formatting", () => {
  const content = ["struct Example {", "  int value;", "};"].join("\n");

  assert.equal(generatedSource(content), `${GENERATED_HEADER}\n\n${content}\n`);
});

// File collection

test("collects multiple generated file groups", () => {
  const files = collectGeneratedFiles(
    new Map([["a.h", "a"]]),
    new Map([["b.ts", "b"]]),
  );

  assert.deepEqual(
    [...files.entries()],
    [
      ["a.h", "a"],
      ["b.ts", "b"],
    ],
  );
});

test("supports empty file collections", () => {
  assert.equal(collectGeneratedFiles().size, 0);
});

test("rejects duplicate generated filenames", () => {
  assert.throws(
    () =>
      collectGeneratedFiles(
        new Map([["a.h", "first"]]),
        new Map([["a.h", "second"]]),
      ),
    /Duplicate generated file/,
  );
});

test("rejects non-string generated content", () => {
  assert.throws(
    () => collectGeneratedFiles(new Map([["a.h", 123]])),
    /Invalid generated content/,
  );
});

test("does not modify source file groups", () => {
  const first = new Map([["a.h", "a"]]);
  const second = new Map([["b.h", "b"]]);

  collectGeneratedFiles(first, second);

  assert.deepEqual([...first.entries()], [["a.h", "a"]]);

  assert.deepEqual([...second.entries()], [["b.h", "b"]]);
});

// File generation

test("creates generated files and parent directories", (t) => {
  const directory = createTemporaryDirectory(t);
  const files = exampleFiles();

  const result = processGeneratedFiles(directory, files);

  assert.deepEqual(result.created, ["generated/example.h"]);

  assert.equal(
    readFileSync(join(directory, "generated/example.h"), "utf8"),
    files.get("generated/example.h"),
  );
});

test("updates stale generated files", (t) => {
  const directory = createTemporaryDirectory(t);
  const files = exampleFiles();

  processGeneratedFiles(directory, files);

  const path = join(directory, "generated/example.h");

  writeFileSync(path, "modified");

  const result = processGeneratedFiles(directory, files);

  assert.deepEqual(result.updated, ["generated/example.h"]);

  assert.equal(readFileSync(path, "utf8"), files.get("generated/example.h"));
});

test("reports unchanged generated files", (t) => {
  const directory = createTemporaryDirectory(t);
  const files = exampleFiles();

  processGeneratedFiles(directory, files);

  const result = processGeneratedFiles(directory, files);

  assert.deepEqual(result.unchanged, ["generated/example.h"]);

  assert.deepEqual(result.created, []);
  assert.deepEqual(result.updated, []);
});

test("does not rewrite unchanged generated files", (t) => {
  const directory = createTemporaryDirectory(t);
  const files = exampleFiles();

  processGeneratedFiles(directory, files);

  const path = join(directory, "generated/example.h");

  const timestamp = new Date("2020-01-01T00:00:00Z");

  utimesSync(path, timestamp, timestamp);

  const before = statSync(path).mtimeMs;

  processGeneratedFiles(directory, files);

  const after = statSync(path).mtimeMs;

  assert.equal(after, before);
});

test("processes generated files in deterministic order", (t) => {
  const directory = createTemporaryDirectory(t);

  const result = processGeneratedFiles(
    directory,
    new Map([
      ["z.h", "z"],
      ["a.h", "a"],
      ["m.h", "m"],
    ]),
  );

  assert.deepEqual(result.created, ["a.h", "m.h", "z.h"]);
});

test("handles empty generation results", (t) => {
  const directory = createTemporaryDirectory(t);

  assert.deepEqual(processGeneratedFiles(directory, new Map()), {
    created: [],
    updated: [],
    unchanged: [],
    missing: [],
    stale: [],
  });
});

// Check mode

test("detects missing generated files without creating them", (t) => {
  const directory = createTemporaryDirectory(t);

  const result = processGeneratedFiles(directory, exampleFiles(), {
    check: true,
  });

  assert.deepEqual(result.missing, ["generated/example.h"]);

  assert.equal(existsSync(join(directory, "generated")), false);

  assert.equal(hasGeneratedFileChanges(result), true);
});

test("detects stale files without modifying them", (t) => {
  const directory = createTemporaryDirectory(t);
  const files = exampleFiles();

  processGeneratedFiles(directory, files);

  const path = join(directory, "generated/example.h");

  writeFileSync(path, "modified");

  const result = processGeneratedFiles(directory, files, { check: true });

  assert.deepEqual(result.stale, ["generated/example.h"]);

  assert.equal(readFileSync(path, "utf8"), "modified");

  assert.equal(hasGeneratedFileChanges(result), true);
});

test("accepts up-to-date generated files", (t) => {
  const directory = createTemporaryDirectory(t);
  const files = exampleFiles();

  processGeneratedFiles(directory, files);

  const result = processGeneratedFiles(directory, files, { check: true });

  assert.deepEqual(result.unchanged, ["generated/example.h"]);

  assert.equal(hasGeneratedFileChanges(result), false);
});

test("reports missing, stale and unchanged files together", (t) => {
  const directory = createTemporaryDirectory(t);

  processGeneratedFiles(
    directory,
    new Map([
      ["unchanged.h", "original"],
      ["stale.h", "old"],
    ]),
  );

  const result = processGeneratedFiles(
    directory,
    new Map([
      ["unchanged.h", "original"],
      ["stale.h", "new"],
      ["missing.h", "new"],
    ]),
    { check: true },
  );

  assert.deepEqual(result.unchanged, ["unchanged.h"]);

  assert.deepEqual(result.stale, ["stale.h"]);

  assert.deepEqual(result.missing, ["missing.h"]);

  assert.deepEqual(result.created, []);
  assert.deepEqual(result.updated, []);
});

test("generation restores a stale file to an up-to-date state", (t) => {
  const directory = createTemporaryDirectory(t);
  const files = exampleFiles();

  processGeneratedFiles(directory, files);

  writeFileSync(join(directory, "generated/example.h"), "modified");

  const stale = processGeneratedFiles(directory, files, { check: true });

  assert.equal(hasGeneratedFileChanges(stale), true);

  processGeneratedFiles(directory, files);

  const clean = processGeneratedFiles(directory, files, { check: true });

  assert.equal(hasGeneratedFileChanges(clean), false);
});

// Path validation

test("rejects absolute generated filenames", (t) => {
  const directory = createTemporaryDirectory(t);

  assert.throws(
    () =>
      processGeneratedFiles(
        directory,
        new Map([[resolve(directory, "example.h"), "content"]]),
      ),
    /Invalid generated filename/,
  );
});

test("rejects paths outside the output directory", (t) => {
  const directory = createTemporaryDirectory(t);

  assert.throws(
    () =>
      processGeneratedFiles(directory, new Map([["../outside.h", "content"]])),
    /must remain inside the repository/,
  );
});

test("rejects empty generated filenames", (t) => {
  const directory = createTemporaryDirectory(t);

  assert.throws(
    () => processGeneratedFiles(directory, new Map([["", "content"]])),
    /Invalid generated filename/,
  );
});

test("rejects the output directory itself as a filename", (t) => {
  const directory = createTemporaryDirectory(t);

  assert.throws(
    () => processGeneratedFiles(directory, new Map([[".", "content"]])),
    /must remain inside the repository/,
  );
});

test("rejects duplicate normalized destinations", (t) => {
  const directory = createTemporaryDirectory(t);

  assert.throws(
    () =>
      processGeneratedFiles(
        directory,
        new Map([
          ["example.h", "first"],
          ["nested/../example.h", "second"],
        ]),
      ),
    /Duplicate generated destination/,
  );

  assert.equal(existsSync(join(directory, "example.h")), false);
});

test("validates all paths before writing any files", (t) => {
  const directory = createTemporaryDirectory(t);

  assert.throws(
    () =>
      processGeneratedFiles(
        directory,
        new Map([
          ["a.h", "valid"],
          ["z/../../outside.h", "invalid"],
        ]),
      ),
    /must remain inside the repository/,
  );

  assert.equal(existsSync(join(directory, "a.h")), false);
});

test("rejects invalid content before writing files", (t) => {
  const directory = createTemporaryDirectory(t);

  assert.throws(
    () =>
      processGeneratedFiles(
        directory,
        new Map([
          ["a.h", "valid"],
          ["z.h", null],
        ]),
      ),
    /Invalid generated content/,
  );

  assert.equal(existsSync(join(directory, "a.h")), false);
});

test("does not delete unrelated files", (t) => {
  const directory = createTemporaryDirectory(t);

  const unrelated = join(directory, "manual.h");

  writeFileSync(unrelated, "handwritten");

  processGeneratedFiles(directory, exampleFiles());

  assert.equal(readFileSync(unrelated, "utf8"), "handwritten");
});
