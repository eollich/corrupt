import { fileURLToPath } from "node:url";

import { loadSchema } from "./codegen/schema.mjs";

import {
  collectGeneratedFiles,
  processGeneratedFiles,
  hasGeneratedFileChanges,
} from "./codegen/files.mjs";

import { generateCpp } from "./codegen/cpp.mjs";
import { generateCli } from "./codegen/cli.mjs";

const ROOT_DIRECTORY = fileURLToPath(new URL("../", import.meta.url));

function parseArguments(args) {
  let check = false;

  for (const argument of args) {
    switch (argument) {
      case "--check":
        if (check) {
          throw new Error("Duplicate argument: --check");
        }

        check = true;
        break;

      default:
        throw new Error(`Unknown argument: ${argument}`);
    }
  }

  return { check };
}

function generateFiles(schema) {
  return collectGeneratedFiles(generateCpp(schema), generateCli(schema));
}

function printResult(result, check) {
  if (check) {
    for (const filename of result.missing) {
      console.error(`Missing: ${filename}`);
    }

    for (const filename of result.stale) {
      console.error(`Stale: ${filename}`);
    }

    if (hasGeneratedFileChanges(result)) {
      console.error("\nGenerated files are out of date. Run npm run generate.");

      process.exitCode = 1;
      return;
    }

    console.log(
      `Generated files are up to date (${result.unchanged.length} files).`,
    );

    return;
  }

  for (const filename of result.created) {
    console.log(`Created: ${filename}`);
  }

  for (const filename of result.updated) {
    console.log(`Updated: ${filename}`);
  }

  console.log(
    `Generation complete: ` +
      `${result.created.length} created, ` +
      `${result.updated.length} updated, ` +
      `${result.unchanged.length} unchanged.`,
  );
}

function main() {
  const options = parseArguments(process.argv.slice(2));

  const schema = loadSchema();

  console.log(
    `Loaded schema v${schema.manifest.version}: ` +
      `${schema.effects.length} effects, ` +
      `${Object.keys(schema.enums).length} enums, ` +
      `${Object.keys(schema.constants).length} constants.`,
  );

  const files = generateFiles(schema);

  const result = processGeneratedFiles(ROOT_DIRECTORY, files, options);

  printResult(result, options.check);
}

try {
  main();
} catch (error) {
  console.error(`Generation failed: ${error.message}`);

  process.exitCode = 1;
}
