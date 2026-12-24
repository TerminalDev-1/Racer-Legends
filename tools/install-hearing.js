// Fetches the model that lets Ara hear you in the C++ version, about 80 MB.
import { createHash } from "node:crypto";
import { createReadStream, createWriteStream, existsSync } from "node:fs";
import { mkdir, rename, unlink } from "node:fs/promises";
import { basename, resolve } from "node:path";
import { pipeline } from "node:stream/promises";

const folder = resolve("data/models/whisper-base.en");
const files = [
  ["onnx/encoder_model_int8.onnx", "3d4c91680a8050bc13b8fd0f9acc9deb19f6e535c83bbf58f13b2c7bbcdf8e8d"],
  ["onnx/decoder_model_merged_int8.onnx", "dd4761a3f7add26afda3512abff4706920404c2517e85a9f2ff090b0c0987909"],
  ["tokenizer.json", "5eb60cec1e77aeeb6869a2bb5a8e01a84c3fe5d072d75369343021fe6f5310d0"],
];
async function verify(file, expected) {
  const hash = createHash("sha256");
  for await (const part of createReadStream(file)) hash.update(part);
  if (hash.digest("hex") !== expected) throw Error("Model checksum mismatch for " + file);
}
await mkdir(folder, { recursive: true });
for (const [name, expected] of files) {
  const path = resolve(folder, basename(name));
  if (existsSync(path)) await verify(path, expected);
  else {
    const temp = path + "." + process.pid + ".part";
    const res = await fetch("https://huggingface.co/onnx-community/whisper-base.en/resolve/main/" + name);
    if (!res.ok) throw Error("Model download failed: " + res.status);
    try {
      await pipeline(res.body, createWriteStream(temp, { flags: "wx" }));
      await verify(temp, expected);
      await rename(temp, path);
    } finally {
      await unlink(temp).catch(() => {});
    }
  }
  console.log("Verified", basename(name));
}
