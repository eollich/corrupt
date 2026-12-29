import { defineConfig } from "@playwright/test";

export default defineConfig({
  testDir: "./tests/browser",

  testMatch: "**/*.spec.mjs",

  fullyParallel: true,

  timeout: 30_000,

  reporter: "list",

  use: {
    baseURL: "http://127.0.0.1:8585",
    headless: true,
  },

  projects: [
    {
      name: "chromium",
      use: {
        browserName: "chromium",
      },
    },
    {
      name: "firefox",
      use: {
        browserName: "firefox",
      },
    },
    {
      name: "webkit",
      use: {
        browserName: "webkit",
      },
    },
  ],

  webServer: {
    command: "node tests/browser/server.mjs",
    url: "http://127.0.0.1:8585",
    reuseExistingServer: false,
    timeout: 10_000,
  },
});
