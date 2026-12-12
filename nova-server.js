import { createHash } from "node:crypto";
import { existsSync, readdirSync, unlinkSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { minds, parse, phrase, prefix, spots } from "./minds.js";

const path = resolve("data/models/LFM3-1.7B-QAD-Q4_0.gguf");
const label = "LFM3 1.7B";
let runtime,
  line = Promise.resolve(),
  waiting = 0;

async function load() {
  const { getLlama, LlamaCompletion, TokenBias } = await import("node-llama-cpp");
  const llama = await getLlama({ gpu: false, build: "never", logLevel: "error" });
  const model = await llama.loadModel({ modelPath: path });
  const names = Object.keys(minds);
  const context = await model.createContext({
    contextSize: 2048,
    sequences: names.length,
    threads: Math.min(6, llama.cpuMathCores),
    batchSize: 512,
  });
  // Answers come straight away; the long reasoning mode stays off.
  const bias = new TokenBias(model.tokenizer);
  for (const token of model.tokenize("<think>", true)) bias.set(token, "never");
  const heads = {};
  for (const name of names) {
    const sequence = context.getSequence({ checkpoints: { max: 4, interval: 100000 } });
    const stamp = createHash("sha256").update(path + prefix(minds[name])).digest("hex").slice(0, 12);
    heads[name] = {
      name,
      sequence,
      file: join(dirname(path), "lfm3-" + name + "-" + stamp + ".state"),
      tokens: [model.tokens.bos, ...model.tokenize(prefix(minds[name]), true)],
      completion: new LlamaCompletion({ contextSequence: sequence }),
    };
  }
  return { model, heads, bias };
}
// Read a character's fixed prompt once and keep a checkpoint after it. Each
// question then only costs its own few tokens. The result is also saved to
// disk, so later starts skip the reading.
async function ready(head) {
  if (head.primed) return;
  const { name, sequence, tokens, file } = head;
  await sequence.clearHistory();
  if (existsSync(file)) {
    try {
      await sequence.loadStateFromFile(file, { acceptRisk: true });
    } catch {
      await sequence.clearHistory();
    }
  }
  if (sequence.nextTokenIndex !== tokens.length) {
    await sequence.clearHistory();
    await sequence.evaluateWithoutGeneratingNewTokens(tokens);
    const folder = dirname(file);
    for (const old of readdirSync(folder))
      if (old.startsWith("lfm3-" + name + "-") && old.endsWith(".state")) unlinkSync(join(folder, old));
    await sequence.saveStateToFile(file);
  }
  await sequence.takeCheckpoint();
  head.primed = true;
}
// One question at a time; characters wait for each other in order.
function queue(job) {
  const run = line.then(job);
  line = run.catch(() => {});
  return run;
}
const boot = () =>
  (runtime ??= load().catch((e) => {
    runtime = null;
    throw e;
  }));

export async function think(name, text, { temperature = 0.1, maxTokens = 90, start = "" } = {}) {
  const { model, heads, bias } = await boot();
  const head = heads[name];
  await ready(head);
  const body = text.replaceAll("<|", "").replaceAll("<tool", "");
  const tokens = [
    ...head.tokens,
    ...model.tokenize(body, false),
    ...model.tokenize("<|im_end|>\n<|im_start|>assistant\n<think></think>" + start, true),
  ];
  const output = await head.completion.generateCompletion(tokens, {
    temperature,
    topK: 50,
    repeatPenalty: { penalty: 1.1 },
    maxTokens,
    tokenBias: () => bias,
    customStopTriggers: ["<|im_end|>", "<|im_start|>", "</think>"],
    signal: AbortSignal.timeout(25000),
  });
  return parse(minds[name], start + output);
}

const about = /\b(?:I|I['’]\w+|me|my|mine|myself)\b/i;
export async function nova({ text, state }) {
  const ask = phrase.nova(text, state);
  for (let attempt = 0; attempt < 3; attempt++) {
    const { calls, say } = await think("nova", ask, { temperature: 0.1 + attempt * 0.35 });
    if (calls.length) return { calls: calls.slice(0, 3), reply: "" };
    // Nova talks about the player and the city, never about herself.
    const reply = say
      .split(/(?<=[.!?]) /)
      .filter((s) => /[.!?]$/.test(s) && !about.test(s))
      .slice(0, 2)
      .join(" ");
    // Announcing a trip has to start one.
    const place = /\b(?:let's go|on (?:the|our) way|heading|off to)\b/i.test(reply) && spots.find((s) => reply.includes(s));
    if (place) return { calls: [{ name: "drive_to", args: { place } }], reply: "" };
    if (reply) return { calls: [], reply: reply.slice(0, 220) };
  }
  return { calls: [], reply: "" };
}
// The client says which outcomes are fair. The officer picks one, or looks
// the driver up first and then decides with what the computer shows.
export async function officer({ reason, said, before, record, options }) {
  const ask = async (facts) => {
    const start = "<tool_call>\n<function=";
    const { calls, say } = await think("officer", phrase.officer({ reason, said, before, ...facts }), { start });
    const call = calls.find((c) => facts.options.includes(c.name));
    return { action: call?.name ?? "", say: call ? say : "" };
  };
  const first = await ask({ options });
  if (first.action !== "check_record") return { checked: false, first: "", ...first };
  const rest = options.filter((o) => o !== "check_record");
  return { checked: true, first: first.say, ...(await ask({ options: rest, record })) };
}
export async function dispatch(chase) {
  // The reply starts inside a tool call, so dispatch always picks a tactic.
  const { calls } = await think("dispatch", phrase.dispatch(chase), { temperature: 0, maxTokens: 20, start: "<tool_call>\n<function=" });
  return { tactic: calls.find((c) => chase.available.includes(c.name))?.name ?? "" };
}

const short = (v, n) => typeof v === "string" && v.length <= n;
const routes = {
  "/api/nova": {
    valid: (b) => short(b.text, 300) && b.text.trim() && short(b.state, 550),
    run: nova,
  },
  "/api/officer": {
    valid: (b) => short(b.reason, 120) && short(b.said, 300) && short(b.before ?? "", 500) && short(b.record, 200) &&
      Array.isArray(b.options) && b.options.length > 0 && b.options.length < 5 && b.options.every((t) => minds.officer.tools.some((s) => s.name === t)),
    run: officer,
  },
  "/api/dispatch": {
    valid: (b) =>
      Number.isFinite(b.mph) && Number.isFinite(b.range) && short(b.results, 300) && Array.isArray(b.available) &&
      b.available.length < 8 && b.available.every((t) => minds.dispatch.tools.some((s) => s.name === t)),
    run: dispatch,
  },
};
export function assistantServer(server) {
  for (const [url, { valid, run }] of Object.entries(routes))
    server.middlewares.use(url, async (req, res) => {
      res.setHeader("Content-Type", "application/json");
      const send = (code, body) => {
        res.statusCode = code;
        res.end(JSON.stringify(body));
      };
      if (req.headers.origin && req.headers.origin !== "http://" + req.headers.host) return send(403, {});
      if (req.method === "GET") {
        const available = existsSync(path);
        // Warm up while the player is still getting started.
        if (available)
          queue(async () => {
            const { heads } = await boot();
            for (const head of Object.values(heads)) await ready(head);
          }).catch((e) => console.error("Nova:", e.message));
        return send(200, { available, model: label });
      }
      if (req.method !== "POST" || !req.headers["content-type"]?.startsWith("application/json")) return send(405, {});
      if (waiting > 3) return send(429, {});
      waiting++;
      try {
        let raw = "";
        req.setEncoding("utf8");
        for await (const part of req) {
          raw += part;
          if (raw.length > 6000) return send(413, {});
        }
        const body = JSON.parse(raw);
        if (!valid(body)) return send(400, {});
        send(200, await queue(() => run(body)));
      } catch (e) {
        console.error("Local model:", e.message);
        send(503, { error: "Local model unavailable" });
      } finally {
        waiting--;
      }
    });
  server.httpServer?.once("close", () => {
    runtime?.then(({ model }) => model.dispose()).catch(() => {});
    runtime = null;
  });
}
