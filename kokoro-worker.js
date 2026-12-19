// Kokoro, the neural voice, in a thread of its own so the dev server never
// waits on it. It reads one sentence at a time and answers with 24 kHz
// samples. Everything runs offline from data/models/kokoro.
import { parentPort, workerData } from "node:worker_threads";
import { env, StyleTextToSpeech2Model, AutoTokenizer } from "@huggingface/transformers";
import { KokoroTTS } from "kokoro-js";

env.cacheDir = workerData.cache;
env.allowRemoteModels = false;
const id = "onnx-community/Kokoro-82M-v1.0-ONNX";

let tts;
try {
  // Full precision: on a laptop CPU it is about three times as fast as the
  // quantised model. A few threads leave room for the game.
  const model = await StyleTextToSpeech2Model.from_pretrained(id, {
    dtype: "fp32",
    device: "cpu",
    session_options: { intraOpNumThreads: workerData.threads, interOpNumThreads: 1 },
  });
  tts = new KokoroTTS(model, await AutoTokenizer.from_pretrained(id));
  parentPort.postMessage({ ready: true });
} catch (e) {
  parentPort.postMessage({ failed: e.message });
}

parentPort.on("message", async ({ job, text, voice, speed }) => {
  try {
    const { audio } = await tts.generate(text, { voice, speed });
    const samples = Float32Array.from(audio);
    parentPort.postMessage({ job, audio: samples }, [samples.buffer]);
  } catch (e) {
    parentPort.postMessage({ job, error: e.message });
  }
});
