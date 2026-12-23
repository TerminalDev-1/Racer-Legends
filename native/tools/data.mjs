// Copies the tables of the original into C++: the cars, the everyday traffic
// and the texts of Anthropic mode.
//   node native/tools/data.mjs
import { writeFileSync } from "node:fs";
const store = {}, q = JSON.stringify, out = new URL("../src/", import.meta.url), from = (f) => import(new URL("../../" + f, import.meta.url));
globalThis.localStorage = { getItem: (k) => store[k] ?? null, setItem: (k, v) => (store[k] = String(v)), removeItem: (k) => delete store[k] };
globalThis.sessionStorage = { getItem: () => null, setItem() {}, removeItem() {} };
globalThis.location = { search: "", hash: "" };
const { streetShapes } = await from("streetcars.js"), { models, hired } = await from("models.js"), { patrolcar } = await from("patrolcar.js"), roast = await from("roast.js");
const hex = (n) => "0x" + n.toString(16).padStart(6, "0"), nums = (l) => "{" + l.join(", ") + "}", rows = (l) => "{" + l.map(nums).join(", ") + "}";
const spec = (s) => (s ? `{${s.floor}, ${s.hub}, ${s.radius}, ${nums(s.arches)}, ${rows(s.rows)}, ${rows(s.cabin)}, ${nums(s.roof)}, ${rows(s.pillars)}, ${[s.w, s.front, s.back, s.nose, s.tail, s.mirror].map((v) => v ?? 0).join(", ")}}` : "{}");
const text = (s) => q(s ?? ""), flag = (b) => (b ? "true" : "false");
const look = (l) => (l ? `{${nums(l.wheel)}, ${hex(l.rim ?? 0xafa6a8)}, ${text(l.lamps)}, ${text(l.tail)}, ${text(l.grille === true ? "plain" : l.grille)}, ${text(l.spoiler)}, ${l.stripe ? hex(l.stripe) : 0}, ${l.band ? hex(l.band) : 0}, ${text(l.sign)}, ${nums(l.pipes ?? [])}, ${["closed", "glassRoof", "lip", "scoop", "flares", "hood", "rack", "spare", "bull", "small", "chrome", "fin", "splitter"].map((k) => flag(l[k])).join(", ")}}` : "{}");
const model = (m) => `  {${q(m.id)}, ${q(m.name)}, ${text(m.kind)}, ${text(m.about)}, ${m.price ?? 0}, ${m.top}, ${m.go}, ${m.grip}, ${m.stop}, ${m.soft}, ${m.eye}, ${m.sound.pitch}, ${flag(m.sound.electric)}, {${m.colors.map(([n, c]) => `{${q(n)}, ${hex(c)}}`).join(", ")}},\n   ${spec(m.spec)},\n   ${look(m.look)}}`;
writeFileSync(new URL("models-data.hpp", out), `#pragma once
// Copied from models.js, streetcars.js and patrolcar.js by tools/data.mjs.
inline const std::map<std::string, CarSpec> streetShapes = {
${Object.entries(streetShapes).map(([k, s]) => `  {${q(k)}, ${spec(s)}}`).join(",\n")}};
inline const std::vector<Model> showroom = {
${models.map(model).join(",\n")}};
inline const std::vector<Model> hire = {
${hired.filter((m) => m.spec).map(model).join(",\n")}};
inline const Model patrolModel =
${model(patrolcar)};
`);
const lines = (l) => l.map((s) => "    " + q(s)).join(",\n");
writeFileSync(new URL("roast.hpp", out), `#pragma once
// Copied from roast.js by tools/data.mjs.
inline const char* const roasts[] = {
${lines(roast.roasts)}};
inline const char* const verdict = ${q(roast.verdict)};
// Name, two lines, quote, small print and an aside.
inline const char* const boards[][6] = {
${roast.boards.map((b) => "    {" + [0, 1, 2, 3, 4, 5].map((i) => (b[i] ? q(b[i]) : "nullptr")).join(", ") + "}").join(",\n")}};
`);
console.log(roast.stories.length, "stories,", roast.more.length, "more,", models.length, "cars", patrolcar.id, Object.keys(patrolcar));
// The characters, exactly as the language model has to read them.
const { minds, prefix, spots } = await from("minds.js"), opening = "<|im_start|>system\n";
const param = ([name, p]) => `{${q(name)}, ${p.type === "integer" ? "Tool::number" : p.enum ? "Tool::choice" : "Tool::text"}, {${(p.enum ?? []).map(q).join(", ")}}}`;
// A long text in pieces, because no compiler likes lines without an end.
const pieces = (s) => (s.match(/[^\n]*\n|[^\n]+$/g) ?? [""]).map((l) => "      " + q(l)).join("\n");
writeFileSync(new URL("minds-data.hpp", out), `#pragma once
// Copied from minds.js by tools/data.mjs.
inline const std::vector<std::string> spots = {${spots.map(q).join(", ")}};
inline const std::vector<Mind> minds = {
${Object.entries(minds).map(([name, m]) => `  {${q(name)},\n${pieces(m.system)},\n${pieces(prefix(m).slice(opening.length + m.system.length))},\n   {${m.tools.map((t) => `{${q(t.name)}, {${Object.entries(t.parameters.properties).map(param).join(", ")}}}`).join(",\n    ")}}}`).join(",\n")}};
`);
// What is held against somebody in court, and how it can be argued with.
const { evidence } = await from("trial.js");
writeFileSync(new URL("trial-data.hpp", out), `#pragma once
// Copied from trial.js by tools/data.mjs.
inline const std::map<std::string, std::vector<Proof>> evidence = {
${Object.entries(evidence).map(([kind, list]) => `  {${q(kind)}, {\n${list.map((p) => `    {${["says", "gap", "hint", "argument", "rebuttal", "doubt", "standing", "direction"].map((k) => q(p[k])).join(",\n     ")},\n     {${p.weak.map((w) => `{${q(w.option)}, ${q(w.argument)}, ${q(w.counter)}}`).join(",\n      ")}}}`).join(",\n")}}}`).join(",\n")}};
`);
