// Downloads Kokoro, the neural voice everybody in the game speaks with, into
// data/models/kokoro: the full-precision model (about 330 MB) and its
// tokenizer. The voices themselves come with the kokoro-js package.
import { env, StyleTextToSpeech2Model, AutoTokenizer } from "@huggingface/transformers";
import { resolve } from "node:path";

const CACHE = resolve("data/models/kokoro");
env.cacheDir = CACHE;
const id = "onnx-community/Kokoro-82M-v1.0-ONNX";
console.log("Downloading Kokoro into " + CACHE);
await StyleTextToSpeech2Model.from_pretrained(id, { dtype: "fp32", device: "cpu" });
await AutoTokenizer.from_pretrained(id);
console.log("Kokoro is ready");
