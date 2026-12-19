import { createHash } from "node:crypto";
import { existsSync, readdirSync, unlinkSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { answers, grounded, minds, parse, phrase, prefix, question, spoken, spots } from "./minds.js";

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
    // Room for the longest character plus a conversation. Once a prompt no
    // longer fits, its start gets cut and everything has to be read again.
    contextSize: 4608,
    sequences: names.length,
    // The game needs the other cores to keep its frame rate.
    threads: Math.min(4, llama.cpuMathCores),
    batchSize: 512,
  });
  // Answers come straight away; the long reasoning mode stays off.
  const bias = new TokenBias(model.tokenizer);
  for (const token of model.tokenize("<think>", true)) bias.set(token, "never");
  // Ara talks about the player and the city, never about herself. Those words
  // are simply not available to her, so nothing has to be taken back later.
  const modest = new TokenBias(model.tokenizer),
    plain = new TokenBias(model.tokenizer);
  for (const b of [modest, plain]) for (const token of model.tokenize("<think>", true)) b.set(token, "never");
  for (const word of ["I", "me", "my", "mine", "myself", "My", "Me"])
    for (const form of [word, " " + word]) {
      const tokens = model.tokenize(form, false);
      if (tokens.length === 1) for (const b of [modest, plain]) b.set(tokens[0], "never");
    }
  // With a fact at hand there is nothing to look up or to operate.
  for (const token of model.tokenize("<tool_call>", true)) plain.set(token, "never");
  const heads = {};
  for (const name of names) {
    const sequence = context.getSequence({ checkpoints: { max: 8, interval: 100000 } });
    const stamp = createHash("sha256").update(path + prefix(minds[name])).digest("hex").slice(0, 12);
    heads[name] = {
      name,
      sequence,
      file: join(dirname(path), "lfm3-" + name + "-" + stamp + ".state"),
      tokens: [model.tokens.bos, ...model.tokenize(prefix(minds[name]), true)],
      completion: new LlamaCompletion({ contextSequence: sequence }),
    };
  }
  for (const { name, tokens } of Object.values(heads))
    if (tokens.length > 3400) console.warn("The " + name + " prompt is getting long: " + tokens.length + " tokens");
  return { model, heads, biases: { bias, modest, plain } };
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

const safe = (text) => text.replaceAll("<|", "").replaceAll("<tool", "");
const ASK = "<|im_end|>\n<|im_start|>assistant\n<think></think>";
// Earlier turns of a conversation, cut into tokens one turn at a time, so the
// start of a later request always matches what was already read.
function memory(model, turns) {
  return turns.flatMap(([user, reply]) => [
    ...model.tokenize(safe(user), false),
    ...model.tokenize(ASK, true),
    ...model.tokenize(safe(reply), false),
    ...model.tokenize("<|im_end|>\n<|im_start|>user\n", true),
  ]);
}
export async function think(name, text, { temperature = 0.1, maxTokens = 90, start = "", turns = [], voice = "bias", signal, onText } = {}) {
  const { model, heads, biases } = await boot();
  const head = heads[name];
  await ready(head);
  const tokens = [
    ...head.tokens,
    ...memory(model, turns),
    ...model.tokenize(safe(text), false),
    ...model.tokenize(ASK + start, true),
  ];
  // `onText` sees the words as they appear and ends the reply by returning false.
  const enough = new AbortController();
  let raw = "",
    count = 0,
    began = 0;
  const output = await head.completion.generateCompletion(tokens, {
    onTextChunk: onText && ((text) => onText((raw += text)) === false && enough.abort()),
    onToken: (list) => {
      began ||= performance.now();
      count += list.length;
    },
    temperature,
    topK: 50,
    repeatPenalty: { penalty: 1.1 },
    maxTokens,
    tokenBias: () => biases[voice],
    customStopTriggers: ["<|im_end|>", "<|im_start|>", "</think>"],
    signal: AbortSignal.any([AbortSignal.timeout(25000), enough.signal, ...(signal ? [signal] : [])]),
    stopOnAbortSignal: true,
  });
  signal?.throwIfAborted();
  const seconds = (performance.now() - began) / 1000;
  return { ...parse(minds[name], start + output), raw: output, rate: count > 3 ? Math.round((count - 1) / seconds) : 0 };
}
// Read a conversation ahead of time, while the officer is still speaking. The
// next answer then only costs its own words.
async function recall(name, turns) {
  const { model, heads } = await boot();
  const head = heads[name],
    { sequence } = head;
  await ready(head);
  const tokens = [...head.tokens, ...memory(model, turns)];
  await sequence.adaptStateToTokens(tokens, false);
  const rest = tokens.slice(sequence.nextTokenIndex);
  if (rest.length) await sequence.evaluateWithoutGeneratingNewTokens(rest);
  await sequence.takeCheckpoint();
}

// One reply from Ara. `write` gets the whole line so far each time it grows.
// With a `fact` she words an answer the game already knows, and with `tell`
// she is the one who starts talking.
export async function nova({ text, state, fact, tell, turns = [] }, { signal, write = () => {} } = {}) {
  const ask = tell ? phrase.tell(state, fact) : phrase.nova(text, state, fact);
  const source = [ask, ...turns.flat(), fact ? "" : minds.nova.system].join("\n");
  for (let attempt = 0; attempt < (fact ? 2 : 3); attempt++) {
    let shown = "";
    const { calls, raw, rate } = await think("nova", ask, {
      turns,
      signal,
      voice: fact ? "plain" : "modest",
      temperature: 0.2 + attempt * 0.3,
      onText(sofar) {
        const line = spoken(sofar);
        if (!grounded(line, source)) return false;
        if (line.length > shown.length) write((shown = line));
        return (line.match(/[.!?…]+(?=\s|$)/g) ?? []).length < 3;
      },
    });
    // A line that went wrong halfway still has its finished sentences.
    const whole = spoken(raw, true);
    const reply = grounded(whole, source) ? whole : spoken(shown, true);
    if (calls.length && !fact) return { calls: calls.slice(0, 3), reply, rate };
    if (reply && (!fact || answers(reply, fact, tell))) {
      // Announcing a trip has to start one.
      const place = !fact && /\b(?:let's go|on (?:the|our) way|heading|off to)\b/i.test(reply) && spots.find((s) => reply.includes(s));
      return { calls: place ? [{ name: "drive_to", args: { place } }] : [], reply, rate };
    }
    if (shown) write("");
  }
  return { calls: [], reply: question(fact ?? "") || (fact ?? "") };
}
// One officer turn. `turns` holds the conversation so far as [message, reply]
// pairs. With `options` the officer ends the talk by calling one of them.
export async function officer({ turns = [], open, asked, said, note, options, ahead, temperature = 0.15 }) {
  if (ahead) {
    await recall("officer", turns);
    return {};
  }
  const start = options ? "<tool_call>\n<function=" : "";
  const { calls, say } = await think("officer", phrase.officer({ open, asked, said, note, options }), {
    turns,
    start,
    temperature,
    maxTokens: options ? 80 : 48,
  });
  const call = options && calls.find((c) => options.includes(c.name));
  return { say: options && !call ? "" : say, action: call?.name ?? "" };
}
// How an answer was meant: scared, a mistake, or anything else.
export async function tone({ asked, said }) {
  const { say } = await think("listener", phrase.listener({ asked, said }), { temperature: 0, maxTokens: 4 });
  return { tone: say.toLowerCase().match(/panic|mistake|calm|joking|rude/)?.[0] ?? "" };
}
// One line from somebody on the street. Without `said` they speak first.
// `leave` means they have had enough and walk on.
export async function stranger({ who, why, now, said, turns = [] }) {
  const ask = phrase.stranger({ who, why, now, said }),
    source = [ask, ...turns.flat()].join("\n");
  for (let attempt = 0; attempt < 2; attempt++) {
    const { calls, raw } = await think("stranger", ask, { turns, temperature: 0.3 + attempt * 0.3, maxTokens: 64 });
    // A small model sometimes writes its tool out loud: "Walk away. See you."
    const left = /\bwalk[_ ]away\b/i.test(raw.replace(/<tool_call>[\s\S]*?(?:<\/tool_call>|$)/g, " "));
    const say = spoken(raw.replace(/<tool_call>[\s\S]*?(?:<\/tool_call>|$)/g, " ").replace(/^\s*\(?walk[_ ]away\)?[.!:,]?\s*/i, ""), true);
    if (say && grounded(say, source)) return { say, leave: left || calls.some((c) => c.name === "walk_away") };
  }
  return { say: "", leave: false };
}
export async function dispatch(chase) {
  // The reply starts inside a tool call, so dispatch always picks a tactic.
  const { calls } = await think("dispatch", phrase.dispatch(chase), { temperature: 0, maxTokens: 20, start: "<tool_call>\n<function=" });
  return { tactic: calls.find((c) => chase.available.includes(c.name))?.name ?? "" };
}

const short = (v, n) => typeof v === "string" && v.length <= n;
const routes = {
  "/api/nova": {
    valid: (b) =>
      short(b.state, 550) &&
      (b.tell === true ? short(b.fact, 400) && b.fact.trim() : short(b.text, 300) && b.text.trim() && (b.fact === undefined || short(b.fact, 400))) &&
      Array.isArray(b.turns ?? []) && (b.turns ?? []).length < 4 &&
      (b.turns ?? []).every((t) => Array.isArray(t) && t.length === 2 && short(t[0], 900) && short(t[1], 400)),
    run: nova,
    stream: true,
  },
  "/api/officer": {
    valid: (b) =>
      Array.isArray(b.turns ?? []) && (b.turns ?? []).length < 13 &&
      (b.turns ?? []).every((t) => Array.isArray(t) && t.length === 2 && short(t[0], 900) && short(t[1], 400)) &&
      (b.ahead === true ||
        (short(b.asked, 300) && short(b.said, 300) && short(b.note, 200) && short(b.open ?? "", 400) &&
          (b.options === undefined ||
            (Array.isArray(b.options) && b.options.length > 0 && b.options.length < 4 && b.options.every((t) => minds.officer.tools.some((s) => s.name === t)))))),
    run: officer,
  },
  "/api/tone": { valid: (b) => short(b.asked, 300) && short(b.said, 300) && b.said.trim(), run: tone },
  "/api/stranger": {
    valid: (b) =>
      short(b.who, 160) && short(b.why, 200) && short(b.now, 200) && (b.said === undefined || (short(b.said, 300) && b.said.trim())) &&
      Array.isArray(b.turns ?? []) && (b.turns ?? []).length < 9 &&
      (b.turns ?? []).every((t) => Array.isArray(t) && t.length === 2 && short(t[0], 700) && short(t[1], 300)),
    run: stranger,
  },
  "/api/dispatch": {
    valid: (b) =>
      Number.isFinite(b.mph) && Number.isFinite(b.range) && short(b.results, 300) && Array.isArray(b.available) &&
      b.available.length < 8 && b.available.every((t) => minds.dispatch.tools.some((s) => s.name === t)),
    run: dispatch,
  },
};
export function assistantServer(server) {
  let aside = null; // Ara's small talk, which makes room for anything else
  for (const [url, { valid, run, stream }] of Object.entries(routes))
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
          }).catch((e) => console.error("Ara:", e.message));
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
          if (raw.length > 14000) return send(413, {});
        }
        const body = JSON.parse(raw);
        if (!valid(body)) return send(400, {});
        const left = new AbortController();
        res.on("close", () => left.abort());
        const { signal } = left;
        if (body.tell) {
          if (waiting > 1) return send(429, {});
          aside = left;
        } else aside?.abort();
        // Ara's reply goes out word by word, one JSON object per line.
        const write = stream && ((text) => res.writableEnded || res.write(JSON.stringify({ text }) + "\n"));
        if (stream) res.setHeader("Content-Type", "application/x-ndjson");
        const answer = await queue(() => {
          signal.throwIfAborted();
          return run(body, { signal, write });
        });
        if (aside === left) aside = null;
        if (stream) res.end(JSON.stringify(answer) + "\n");
        else send(200, answer);
      } catch (e) {
        if (e.name !== "AbortError") console.error("Local model:", e.message);
        if (res.headersSent) res.end();
        else send(503, { error: "Local model unavailable" });
      } finally {
        waiting--;
      }
    });
  server.httpServer?.once("close", () => {
    runtime?.then(({ model }) => model.dispose()).catch(() => {});
    runtime = null;
  });
}
