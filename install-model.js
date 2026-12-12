import { createHash } from "node:crypto";
import { createReadStream, createWriteStream, existsSync } from "node:fs";
import { mkdir, rename, unlink } from "node:fs/promises";
import { pipeline } from "node:stream/promises";
import { resolve } from "node:path";

const name = "LFM3-1.7B-QAD-Q4_0.gguf";
const path = resolve("data/models", name);
const expected =
  "43a7d09a0e9cba91b63eb7052488b9564569bddfd65754d2e426465e572a7452";
async function verify(file) {
  const hash = createHash("sha256");
  for await (const part of createReadStream(file)) hash.update(part);
  if (hash.digest("hex") !== expected)
    throw Error("Model checksum mismatch for " + file);
}
await mkdir("data/models", { recursive: true });
if (existsSync(path)) await verify(path);
else {
  const temp = path + "." + process.pid + ".part";
  const res = await fetch(
    "https://huggingface.co/LiquidAI/LFM3-1.7B-GGUF/resolve/main/" +
      name +
      "?download=true",
  );
  if (!res.ok) throw Error("Model download failed: " + res.status);
  try {
    await pipeline(res.body, createWriteStream(temp, { flags: "wx" }));
    await verify(temp);
    await rename(temp, path);
  } finally {
    await unlink(temp).catch(() => {});
  }
}
console.log("Verified", name);
