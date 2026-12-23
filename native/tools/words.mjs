// Makes assets/words.gz, the book that tells the voices how to say a word:
// every word in the texts of the original game and all everyday words that its
// language model knows, in American and British English. A word sounds
// different before a vowel, at the end of a sentence and on its own, so each
// has up to four ways per accent. Little words that melt together, such as
// "in the", are in there as pairs. Run it in the folder of the original game,
// with its packages installed: node native/tools/words.mjs
import { readdirSync, readFileSync, writeFileSync } from "node:fs";
import { gzipSync } from "node:zlib";
import { Worker, isMainThread, parentPort, workerData } from "node:worker_threads";
import { fileURLToPath, pathToFileURL } from "node:url";
import { resolve } from "node:path";

const load = (path) => import(pathToFileURL(resolve("node_modules", path)).href);
const tidy = (s) => s.replace(/ʲ/g, "j").replace(/r/g, "ɹ").replace(/x/g, "k").replace(/ɬ/g, "l").trim();

if (!isMainThread) {
  const { phonemize } = await load("phonemizer/dist/phonemizer.js");
  const { language, words } = workerData;
  const [bob] = await phonemize("Bob", language), [emma] = await phonemize("Emma", language);
  const ways = [
    [(w) => "Bob " + w + " Bob", bob + " ", " " + bob],
    [(w) => "Bob " + w + " Emma", bob + " ", " " + emma],
    [(w) => "Bob " + w, bob + " ", ""],
    [(w) => w, "", ""],
  ];
  const out = words.map(() => []);
  for (const [frame, before, after] of ways)
    for (let i = 0; i < words.length; i++) {
      const word = { yeah: "ye'a", i: "I" }[words[i]] ?? words[i];
      const said = (await phonemize(frame(word), language)).join(" ");
      out[i].push(said.startsWith(before) && said.endsWith(after) && said.length > before.length + after.length ? tidy(said.slice(before.length, said.length - after.length)) : null);
    }
  parentPort.postMessage(out);
} else {
  const { getLlama } = await load("node-llama-cpp/dist/index.js");
  const llama = await getLlama({ gpu: false, build: "never", logLevel: "error" });
  const model = await llama.loadModel({ modelPath: resolve("data/models/LFM3-1.7B-QAD-Q4_0.gguf"), vocabOnly: true });
  const small = new Set(), big = new Set();
  const add = (w) => {
    if (/^[A-Z]{2,5}$/.test(w)) big.add(w);
    small.add(w.toLowerCase());
  };
  for (let i = 0; i < 124893; i++) {
    const w = model.detokenize([i]);
    if (/^ (?:[A-Za-z][a-z']+|[A-Z]{2,5})$/.test(w)) add(w.slice(1));
  }
  for (const f of readdirSync(".").filter((f) => f.endsWith(".js")))
    for (const [, a, b, c] of readFileSync(f, "utf8").matchAll(/"((?:[^"\\\n]|\\.)*)"|'((?:[^'\\\n]|\\.)*)'|`((?:[^`\\]|\\.)*)`/g))
      for (const w of (a ?? b ?? c).replace(/\$\{[^}]*\}/g, " ").match(/[A-Za-z]+(?:'[A-Za-z]+)*/g) ?? []) if (!/[a-z][A-Z]/.test(w)) add(w);
  for (const letter of "abcdefghijklmnopqrstuvwxyz") small.add(letter);
  for (const w of "zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty thirty forty fifty sixty seventy eighty ninety hundred thousand million billion".split(" ")) small.add(w);
  const words = [...small].sort(), capitals = [...big].filter((w) => w !== "I").sort(), 
    little = "a an the I you he she it we they me him her us them my your his its our their this that these those to of in on at for from with by as and or but if so not no do does did is are was were be been am have has had can could will would should may might must than then there what when who how out up into over about don't just get got go".split(" "),
    pairs = little.flatMap((a) => little.map((b) => a + " " + b)),
    all = [...words, ...capitals, ...pairs];
  console.log(words.length + " words and " + capitals.length + " in capitals");
  const PARTS = 5, jobs = [];
  for (const language of ["en-us", "en"])
    for (let i = 0; i < PARTS; i++)
      jobs.push(new Promise((done, fail) => {
        const part = all.filter((_, k) => k % PARTS === i);
        new Worker(fileURLToPath(import.meta.url), { workerData: { language, words: part } }).on("message", done).on("error", fail);
      }));
  const parts = await Promise.all(jobs);
  const said = (accent, k) => parts[accent * PARTS + (k % PARTS)][Math.floor(k / PARTS)];
  const known = new Map();
  let text = "";
  all.forEach((word, k) => {
    // Leave out whatever follows from the way before it.
    const fields = [0, 1].flatMap((accent) => {
      const [middle, vowel, end, alone] = said(accent, k);
      const base = middle ?? alone;
      return [base, vowel ?? base, end ?? base, alone].map((v, i, a) => (i && v === a[i === 3 ? 2 : 0] ? "" : v));
    });
    const line = fields.join("\t").replace(/\t+$/, "");
    if (word.includes(" ")) {
      // Only pairs that sound different from their two words.
      const [a, b] = word.split(" ").map((w) => all.indexOf(w.toLowerCase()));
      const open = (s) => /^[ˈˌ]?[aeiouæɑɐɒɔəɚɛɜɪʊʌᵻ]/.test(s);
      const two = [0, 1].every((accent) => [0, 1, 2].every((way) => {
        const after = said(accent, b)[way];
        return said(accent, k)[way] === null || said(accent, k)[way] === said(accent, a)[open(after ?? "") ? 1 : 0] + " " + after;
      }));
      if (!two) text += word.toLowerCase() + "\t" + line + "\n";
      return;
    }
    if (word === word.toLowerCase()) known.set(word, line);
    else if (known.get(word.toLowerCase()) === line) return;
    text += word + "\t" + line + "\n";
  });
  const packed = gzipSync(text, { level: 9 });
  writeFileSync("native/assets/words.gz", packed);
  console.log(text.length + " letters, " + packed.length + " bytes packed");
  process.exit(0);
}
