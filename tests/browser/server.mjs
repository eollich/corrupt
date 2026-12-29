import { createServer } from "node:http";
import { readFile } from "node:fs/promises";
import { extname } from "node:path";

const ROOT = new URL("../../", import.meta.url);

const PORT = 8585;
const HOST = "127.0.0.1";

const MIME_TYPES = {
  ".html": "text/html; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".mjs": "text/javascript; charset=utf-8",
  ".wasm": "application/wasm",
};

const server = createServer(async (req, res) => {
  const pathname = new URL(req.url, `http://${HOST}:${PORT}`).pathname;

  const path = pathname === "/" ? "/tests/browser/index.html" : pathname;

  if (!path.startsWith("/dist/") && !path.startsWith("/tests/browser/")) {
    res.writeHead(404);
    res.end("Not found");
    return;
  }

  try {
    const file = new URL(`.${path}`, ROOT);
    const data = await readFile(file);

    res.writeHead(200, {
      "Content-Type": MIME_TYPES[extname(path)] ?? "application/octet-stream",
      "Cache-Control": "no-store",
    });

    res.end(data);
  } catch {
    res.writeHead(404);
    res.end("Not found");
  }
});

server.listen(PORT, HOST, () => {
  console.log(`Browser test server: http://${HOST}:${PORT}`);
});
