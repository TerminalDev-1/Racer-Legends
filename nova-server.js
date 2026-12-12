import { existsSync } from "node:fs";
import { resolve } from "node:path";

const path = resolve("data/models/Qwen3-0.6B-Q8_0.gguf");
let runtime,
  busy = false;

async function load() {
  const { getLlama, LlamaCompletion } = await import("node-llama-cpp");
  const llama = await getLlama({ gpu: false, build: "never" });
  const model = await llama.loadModel({ modelPath: path });
  const context = await model.createContext({
    contextSize: 1536,
    threads: 4,
    batchSize: 256,
  });
  const completion = new LlamaCompletion({
    contextSequence: context.getSequence(),
  });
  return { model, completion, llama, context };
}

// Small talk runs as plain text. A 0.6B model answers far better when it
// copies the tone of examples than when it fills in a JSON form.
const facts =
  "The city: Pacific Coast, a driving game by the ocean. The Marina has sailboats and wooden docks. " +
  "North Pier is a long pier at the far north end. Old Town has brick houses with red roofs. " +
  "City Center has the tallest towers. Central Park is full of trees. Ocean Drive follows the sea. " +
  "The car is an orange supercar with a top speed of 302 mph. ";
const examples = [
  ["do you like my car", "Orange, loud and 302 mph flat out. What's not to like?"],
  ["is this city any good", "Sunset on Ocean Drive settles that one. Old Town is worth a slow lap too."],
  ["tell me about north pier", "It's the long pier at the far north end. Quiet, all ocean, great for a run up the coast."],
  ["should i steal something", "Bold plan with the police around. A teller shift pays $90 and nobody chases you."],
  ["tell me a joke", "Why did the car take a nap? It was tired. All four of them."],
];
async function chat(text, state) {
  const { model, completion } = await runtime;
  const turn = (role, body) =>
    "<|im_start|>" + role + "\n" + body + "<|im_end|>\n";
  const prompt =
    turn(
      "system",
      "You are Nova, the witty co-pilot in the passenger seat. " +
        facts +
        "Right now: " +
        state +
        " Reply in one or two short, casual sentences about what was asked.",
    ) +
    examples
      .map(([q, a]) => turn("user", q) + turn("assistant", a))
      .join("") +
    turn("user", text.replaceAll("<|", "") + " /no_think") +
    "<|im_start|>assistant\n<think>\n\n</think>\n\n";
  const tokens = model.tokenize(prompt, true);
  // Nova talks about the player and the city, not about herself. Drop those
  // sentences and draw again when nothing is left; the prompt stays cached.
  for (let attempt = 0; attempt < 4; attempt++) {
    const reply = await completion.generateCompletion(tokens, {
      temperature: 0.55 + attempt * 0.15,
      topP: 0.88,
      maxTokens: 60,
      customStopTriggers: ["<|im_end|>", "\n"],
      signal: AbortSignal.timeout(20000),
    });
    const kept = reply
      .trim()
      .split(/(?<=[.!?]) /)
      .filter((s) => /[.!?]$/.test(s) && !/\b(?:I|I['’]\w+|me|my|mine|myself)\b/i.test(s))
      .join(" ");
    if (kept) return kept.slice(0, 220);
  }
  return "";
}

export async function ask(text, state, tools) {
  if (busy) throw Error("Still answering");
  busy = true;
  try {
    const { model, completion, llama } = await (runtime ??= load().catch(
      (e) => {
        runtime = null;
        throw e;
      },
    ));
    if (!tools.length) return { tool: "chat", reply: await chat(text, state) };
    const system =
      "You are Nova, the phone assistant in Pacific Coast, a driving game. " +
      "For an explicit game action select the closest tool. For conversation, questions or unclear speech select chat. " +
      "State: " +
      state +
      " Talk like a relaxed friend in the passenger seat. Say you and your. Never say I, me, or my. Never claim an action is done. Answer the question in one short sentence using the state. " +
      (tools.length
        ? "For the user's request choose from these actions: " +
          tools.join(", ") +
          "."
        : "Answer the question in chat using only these game facts.");
    const prompt =
      "<|im_start|>system\n" +
      system +
      "<|im_end|>\n<|im_start|>user\n" +
      text.replaceAll("<|", "") +
      " /no_think<|im_end|>\n<|im_start|>assistant\n<think>\n\n</think>\n\n";
    const grammar = await llama.createGrammarForJsonSchema({
      type: "object",
      properties: {
        tool: { enum: ["chat", ...tools] },
        reply: { type: "string", maxLength: 180 },
      },
    });
    const output = await completion.generateCompletion(
      model.tokenize(prompt, true),
      {
        grammar,
        temperature: 0,
        maxTokens: 96,
        signal: AbortSignal.timeout(30000),
      },
    );
    return grammar.parse(output);
  } finally {
    busy = false;
  }
}

export function assistantServer(server) {
  server.middlewares.use("/api/nova", async (req, res) => {
    res.setHeader("Content-Type", "application/json");
    const send = (code, body) => {
      res.statusCode = code;
      res.end(JSON.stringify(body));
    };
    if (
      req.headers.origin &&
      req.headers.origin !== "http://" + req.headers.host
    )
      return send(403, {});
    if (req.method === "GET")
      return send(200, { available: existsSync(path), model: "Qwen3 0.6B" });
    if (
      req.method !== "POST" ||
      !req.headers["content-type"]?.startsWith("application/json")
    )
      return send(405, {});
    if (busy) return send(429, {});
    try {
      let raw = "";
      req.setEncoding("utf8");
      for await (const part of req) {
        raw += part;
        if (raw.length > 6000) return send(413, {});
      }
      const { text, state, tools } = JSON.parse(raw);
      if (
        typeof text !== "string" ||
        !text.trim() ||
        text.length > 300 ||
        typeof state !== "string" ||
        state.length > 550 ||
        !Array.isArray(tools) ||
        tools.length > 65 ||
        !tools.every(
          (t) => typeof t === "string" && /^[a-z0-9 ]{1,44}$/.test(t),
        )
      )
        return send(400, {});
      send(200, await ask(text, state, tools));
    } catch (e) {
      console.error("Nova:", e.message);
      send(503, { error: "Local model unavailable" });
    }
  });
  server.httpServer?.once("close", () => {
    runtime?.then(({ model }) => model.dispose()).catch(() => {});
    runtime = null;
  });
}
