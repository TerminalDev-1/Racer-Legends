import { createHash } from "node:crypto";
import { createReadStream, createWriteStream, existsSync } from "node:fs";
import { mkdir, rename, unlink } from "node:fs/promises";
import { pipeline } from "node:stream/promises";
import { resolve } from "node:path";

const name = "Qwen3-0.6B-Q8_0.gguf";
const path = resolve("data/models", name);
const expected =
  "9465e63a22add5354d9bb4b99e90117043c7124007664907259bd16d043bb031";
async function verify(file) {
  const hash = createHash("sha256");
  for await (const part of createReadStream(file)) hash.update(part);
  if (hash.digest("hex") !== expected)
    throw Error("Qwen checksum mismatch for " + file);
}
await mkdir("data/models", { recursive: true });
if (existsSync(path)) await verify(path);
else {
  const temp = path + "." + process.pid + ".part";
  const res = await fetch(
    "https://huggingface.co/Qwen/Qwen3-0.6B-GGUF/resolve/main/" +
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
