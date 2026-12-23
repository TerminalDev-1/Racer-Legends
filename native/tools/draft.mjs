// Turns one of the original JavaScript files into a first draft in C++. It
// keeps the layout, the comments and every number, and leaves the parts it
// cannot know (types of objects, mostly) to be finished by hand.
//   node native/tools/draft.mjs sites.js > native/src/sites.cpp
import { readFileSync } from "node:fs";
import { parseAst } from "vite";
const file = process.argv[2];
const src = readFileSync(new URL("../../" + file, import.meta.url), "utf8").replaceAll("\r\n", "\n");
const ast = parseAst(src, { lang: "js" });
const LOOK = ["color", "map", "metalness", "roughness", "clearcoat", "clearcoatRoughness", "emissive", "emissiveIntensity", "envMapIntensity", "opacity", "alphaTest", "side", "transparent", "depthWrite", "depthTest", "fog", "vertexColors", "flat", "blending", "polygonOffset"];
const MATHS = { round: "util::round", sign: "util::sign", max: "util::most", min: "util::least", random: "util::random" };
const NODE = /^(Mesh|Group|Object3D|InstancedMesh|Sprite)$/;
const NODEY = new Set(["root", "mesh", "group", "car", "body", "scene"]);
// What a parameter usually is, going by its name. hints.json knows better for
// single files.
const USUAL = { geo: "const T::Geometry&", geometry: "const T::Geometry&", mat: "const T::Mat&", material: "const T::Mat&", m: "const T::Mat&", stone: "const T::Mat&", round: "const T::Geometry&", parent: "const T::Object3D&", text: "const std::string&", label: "const std::string&", name: "const std::string&", board: "const Board&", group: "const Grouper&", phase: "const T::Ref<double>&", clock: "const T::Ref<double>&", list: "const auto&", shadow: "bool", kind: "const std::string&" };
const hints = { ...USUAL, ...(JSON.parse(readFileSync(new URL("hints.json", import.meta.url), "utf8"))[file] ?? {}) };
const known = (name) => hints[name];
const types = new Map(); // names seen so far
const alias = new Map(); // box -> g.box
const DRAW = new Set(["box", "tree", "bush", "lamp", "palmTree", "finish", "house", "furniture", "root", "bulb"]);
const kids = (n) =>
  Object.entries(n)
    .filter(([k]) => k !== "type" && k !== "start" && k !== "end")
    .flatMap(([, v]) => (Array.isArray(v) ? v : [v]))
    .filter((v) => v && typeof v.type === "string")
    .sort((a, b) => a.start - b.start);
// The source of a node, with the parts inside it translated.
function weave(n, gap = (s) => s, skip = new Set()) {
  let out = "",
    at = n.start,
    last = -1;
  for (const k of kids(n)) {
    if (k.start < at || (k.start === last && k.end === at)) continue;
    out += gap(src.slice(at, k.start));
    if (!skip.has(k)) out += gen(k, n);
    at = k.end;
    last = k.start;
  }
  return out + gap(src.slice(at, n.end));
}
const isT = (n) => n?.type === "MemberExpression" && n.object.name === "T";
function infer(n) {
  if (!n) return "auto";
  switch (n.type) {
    case "Literal":
      return typeof n.value === "number" ? "double" : typeof n.value === "string" ? "std::string" : typeof n.value === "boolean" ? "bool" : "auto";
    case "TemplateLiteral": return "std::string";
    case "UnaryExpression": return n.operator === "!" ? "bool" : "double";
    case "UpdateExpression": return "double";
    case "BinaryExpression":
      if (/^[<>]=?$|^[!=]==?$|^in$/.test(n.operator)) return "bool";
      return n.operator === "+" && [n.left, n.right].some((s) => infer(s) === "std::string") ? "std::string" : "double";
    case "LogicalExpression": {
      const a = infer(n.left), b = infer(n.right);
      return n.operator === "??" ? b : a === "bool" || b === "bool" ? "bool" : b;
    }
    case "ConditionalExpression": {
      const a = infer(n.consequent);
      return a === "auto" ? infer(n.alternate) : a;
    }
    case "CallExpression":
      if (n.callee.type === "MemberExpression") {
        if (n.callee.object.name === "Math") return "double";
        if (/^(set|scale|clone|copy|normalize|sub|add|multiplyScalar|lerp|translate|rotate[XYZ])$/.test(n.callee.property.name)) return infer(n.callee.object);
        if (/^(some|every|includes|has)$/.test(n.callee.property.name)) return "bool";
        if (/^(toFixed|toUpperCase|padStart|replace|join)$/.test(n.callee.property.name)) return "std::string";
      }
      return /^(random|hash|smooth|height|noise|clamp|lerp|near|rnd|r)$/.test(n.callee.name ?? "") ? "double" : "auto";
    case "NewExpression": return "auto";
    case "Identifier": return types.get(n.name)?.type ?? "auto";
    case "MemberExpression":
      if (n.object.name === "Math") return "double";
      if (n.computed) return "auto";
      return /^(x|y|z|w|h|l|length|width|height|r|g|b|yaw|turn|value|depth|side|count|north|south|east|west)$/.test(n.property.name) ? "double" : "auto";
  }
  return "auto";
}
// Whether a value is one of the things on the stage, which are handled by pointer.
function pointer(n) {
  if (n.type === "Identifier") return types.get(n.name)?.pointer ?? NODEY.has(n.name);
  if (n.type === "NewExpression") return isT(n.callee) && (NODE.test(n.callee.property.name) || /Material|Texture/.test(n.callee.property.name));
  if (n.type === "CallExpression") return ["strut", "add"].includes(n.callee.name);
  if (n.type === "MemberExpression") return ["root", "parent", "material", "mesh"].includes(n.property.name);
  return false;
}
const numbers = (n) => n.type === "ArrayExpression" && n.elements.length && n.elements.every((e) => e && infer(e) === "double");
const list = (nodes) => nodes.map((e) => gen(e)).join(", ");
function lambda(n, head) {
  const usual = each;
  each = null;
  const params = n.params.map((p, i) => {
    if (!usual || p.type !== "Identifier" || (known(p.name) && i)) return param(p);
    types.set(p.name, { type: i || usual === "double" ? "double" : "auto", pointer: !i && NODEY.has(p.name) });
    return { text: `${i ? "double" : usual} ${p.name}` };
  });
  const opened = params.map((p) => p.open).filter(Boolean).join(" ");
  const args = params.map((p) => p.text).join(", ");
  if (n.body.type !== "BlockStatement") return `${head}(${args}) { ${opened ? opened + " " : ""}return ${gen(n.body)}; }`;
  const body = weave(n.body);
  return `${head}(${args}) ${opened ? "{ " + opened + body.slice(1) : body}`;
}
let hidden = 0,
  each = null; // what a callback is given, while one is being written
function param(p) {
  if (p.type === "AssignmentPattern") {
    const inner = param(p.left), t = infer(p.right);
    const told = known(p.left.name);
    if (p.left.type === "Identifier" && !told) types.set(p.left.name, { type: t });
    return { ...inner, text: (told || t === "auto" ? inner.text : `${t} ${p.left.name}`) + " = " + gen(p.right) };
  }
  if (p.type === "ObjectPattern" || p.type === "ArrayPattern") {
    const name = "a" + ++hidden;
    return { text: `const auto& ${name}`, open: unpack(p, name) };
  }
  if (known(p.name)) {
    const t = known(p.name);
    types.set(p.name, { type: t.replace(/^const |&$/g, ""), pointer: /Object3D|Mat|Node/.test(t) });
    return { text: `${t} ${p.name}` };
  }
  if (NODEY.has(p.name)) {
    types.set(p.name, { type: "auto", pointer: p.name !== "scene" });
    return { text: p.name === "scene" ? "T::Scene& scene" : `const T::Object3D& ${p.name}` };
  }
  types.set(p.name, { type: "double" });
  return { text: `double ${p.name}` };
}
function unpack(pattern, from) {
  if (pattern.type === "ArrayPattern") return `const auto& [${pattern.elements.map((e, i) => (e ? gen(e) : "_" + i)).join(", ")}] = ${from};`;
  const out = [];
  for (const p of pattern.properties) {
    const key = p.key?.name, name = p.value?.name ?? p.value?.left?.name;
    if (DRAW.has(key) && !["root", "bulb"].includes(key)) alias.set(name, `${from}.${key}`);
    else out.push(`const auto ${name} = ${from}.${key};`), types.set(name, { type: "double", pointer: key === "root" });
  }
  return out.join(" ");
}
function declare(n, inFor) {
  const parts = n.declarations.map((d) => {
    if (d.id.type !== "Identifier") {
      const from = gen(d.init);
      if (d.init.type === "Identifier" || d.id.type === "ArrayPattern") return { split: unpack(d.id, from) || ";" };
      const name = "a" + ++hidden;
      return { split: `const auto ${name} = ${from}; ${unpack(d.id, name)}` };
    }
    const told = known("let " + d.id.name);
    if (told) {
      types.set(d.id.name, { type: told, pointer: /Object3D|Mat>|Mat$|\*$/.test(told) && !/vector|map/.test(told) });
      alias.delete(d.id.name);
      const empty = !d.init || (d.init.type === "ArrayExpression" && !d.init.elements.length) || (d.init.type === "NewExpression" && !d.init.arguments.length);
      return { split: `${told} ${d.id.name}${empty ? "" : " = " + gen(d.init)};`.replace(/^/, "") };
    }
    const kind = d.init ? infer(d.init) : "double";
    if (d.init && numbers(d.init)) {
      types.set(d.id.name, { type: "auto" });
      return { split: `const std::vector<double> ${d.id.name}{${list(d.init.elements)}};` };
    }
    types.set(d.id.name, { type: kind, pointer: d.init && (pointer(d.init) || (d.init.type === "CallExpression" && /^(add|mesh|strut|part|put)$/.test(d.init.callee.name ?? ""))) });
    alias.delete(d.id.name);
    return { kind, text: d.id.name + (d.init ? " = " + gen(d.init) : " = 0"), d };
  });
  const fixed = n.kind === "const" ? "const " : "";
  if (inFor) return "double " + parts.map((p) => p.text).join(", ");
  let out = "", was = null;
  parts.forEach((p, i) => {
    const gap = i ? src.slice(n.declarations[i - 1].end, n.declarations[i].start).replace(",", "") : "";
    const type = p.split ? "" : p.kind === "auto" ? (p.d.init.type === "ArrowFunctionExpression" ? "auto " : "auto ") : p.kind + " ";
    const pre = p.kind === "auto" ? (n.kind === "const" && p.d.init.type !== "NewExpression" ? "const auto " : "auto ") : fixed + type;
    if (p.split) out += (out && !out.endsWith(";") ? ";" : "") + gap + p.split;
    else if (i && was === pre && p.kind !== "auto") out += "," + gap + p.text;
    else out += (i && !out.endsWith(";") ? ";" : "") + gap + pre + p.text;
    was = p.split ? null : pre;
  });
  return out.endsWith(";") ? out : out + ";";
}
function gen(n, parent) {
  switch (n.type) {
    case "ImportDeclaration": {
      const from = n.source.value;
      return from.startsWith("./") ? `#include "${from.slice(2).replace(".js", ".hpp")}"` : `#include "../engine/graphics.hpp" // ${from}`;
    }
    case "ExportNamedDeclaration": return n.declaration ? gen(n.declaration, n) : "// " + src.slice(n.start, n.end);
    case "VariableDeclaration":
      if (parent?.type === "ForStatement") return declare(n, true);
      return (parent?.type === "Program" ? "static " : "") + declare(n);
    case "FunctionDeclaration": {
      const top = !parent || parent.type === "Program" || parent.type === "ExportNamedDeclaration";
      types.set(n.id.name, { type: "auto" });
      return top ? lambda(n, `void ${n.id.name}`) : lambda(n, `auto ${n.id.name} = [&]`) + ";";
    }
    case "ArrowFunctionExpression":
    case "FunctionExpression": return lambda(n, "[&]");
    case "ForOfStatement": {
      const id = n.left.type === "VariableDeclaration" ? n.left.declarations[0].id : n.left;
      let what = gen(n.right), kind = "const auto& ";
      if (id.type === "Identifier") {
        const flat = numbers(n.right);
        types.set(id.name, { type: flat ? "double" : "auto" });
        if (flat) kind = "double ";
      } else for (const e of id.elements ?? id.properties.map((p) => p.value)) if (e?.name) types.set(e.name, { type: "double" }), alias.delete(e.name);
      const names = id.type === "Identifier" ? id.name : id.type === "ArrayPattern" ? `[${id.elements.map((e, i) => e?.name ?? "_" + i).join(", ")}]` : "a" + ++hidden;
      const body = gen(n.body, n), open = id.type === "ObjectPattern" ? unpack(id, names) : "";
      return `for (${kind}${names} : ${what}) ${open ? (n.body.type === "BlockStatement" ? "{ " + open + body.slice(1) : `{ ${open} ${body} }`) : body}`;
    }
    case "ArrayExpression":
      if (!n.elements.length) return "{}";
      if (numbers(n)) return `Each{${list(n.elements)}}`;
      if (n.elements.every((e) => infer(e) === "std::string")) return `Words{${list(n.elements)}}`;
      if (n.elements.every((e) => e.type === "ArrayExpression")) {
        const same = n.elements.every(numbers);
        const rows = n.elements.map((e, i) => {
          const gap = i ? src.slice(n.elements[i - 1].end, e.start) : "";
          return gap + (same ? `std::array<double, ${e.elements.length}>{${list(e.elements)}}` : `std::tuple{${e.elements.map((x) => (infer(x) === "double" ? `double(${gen(x)})` : infer(x) === "std::string" ? `std::string(${gen(x)})` : gen(x))).join(", ")}}`);
        });
        return `std::vector{${rows.join("")}}`;
      }
      return `{${list(n.elements)}}`;
    case "ObjectExpression": {
      const props = n.properties.map((p) => (p.type === "SpreadElement" ? { key: "...", text: "/* " + src.slice(p.start, p.end) + " */" } : { key: p.key.name ?? p.key.value, text: `.${p.key.name ?? p.key.value} = ${gen(p.value)}` }));
      if (props.every((p) => LOOK.includes(p.key))) props.sort((a, b) => LOOK.indexOf(a.key) - LOOK.indexOf(b.key));
      return `{${props.map((p) => p.text).join(", ")}}`;
    }
    case "NewExpression":
      if (isT(n.callee)) {
        const name = n.callee.property.name;
        if (/^(Vector|Matrix|Quaternion|Color|Euler|Shape)/.test(name) && !n.arguments.length) return `T::${name}()`;
        return `T::${name}(${list(n.arguments)})`;
      }
      return weave(n);
    case "ExpressionStatement": {
      // C++ may work out the arguments of a call in any order, and the random
      // numbers have to be drawn in the order of the original.
      const text = weave(n), side = n.expression.left?.property?.name;
      if (side === "colorSpace" || side === "needsUpdate") return "";
      if (side === "onBeforeCompile") return text.replace("[&](double", "[=](T::Shader&");
      const dice = text.match(/\brandom\(\)/g)?.length ?? 0;
      if (dice < 2 || /\{\n/.test(text)) return text;
      let i = 0;
      return `{ const double dice[] = {${Array(dice).fill("random()").join(", ")}}; ${text.replace(/\brandom\(\)/g, () => `dice[${i++}]`)} }`;
    }
    case "CallExpression": {
      const c = n.callee;
      if (c.type === "MemberExpression" && !c.computed) {
        const name = c.property.name;
        if (name === "push") return n.arguments.length === 1 ? `${gen(c.object)}.push_back(${gen(n.arguments[0])})` : n.arguments.map((a) => (a.type === "SpreadElement" ? `util::append(${gen(c.object)}, ${gen(a.argument)})` : `${gen(c.object)}.push_back(${gen(a)})`)).join(", ");
        if (name === "toFixed") return `T::fixed(${gen(c.object)}, ${list(n.arguments)})`;
        if (name === "length") return `${gen(c.object)}.length()`;
        if (name === "replace" && c.object.type !== "Literal") return `T::replaced(${gen(c.object)}, ${list(n.arguments)})`;
        if (name === "toUpperCase") return `util::upper(${gen(c.object)})`;
        if (/^(map|filter|some|every|find|forEach)$/.test(name) && /Function/.test(n.arguments[0]?.type)) {
          const fn = n.arguments[0], flat = numbers(c.object);
          const what = flat ? `std::vector<double>{${list(c.object.elements)}}` : gen(c.object);
          each = flat ? "double" : "const auto&";
          const call = lambda(fn, "[&]");
          each = null;
          return `util::${name === "forEach" ? "each" : name}(${what}, ${call})`;
        }
        if (name === "forEach") return `util::each(${gen(c.object)}, ${list(n.arguments)})`;
        if (name === "clamp" && c.object.property?.name === "MathUtils") return `util::clamp(${list(n.arguments)})`;
        if (/^(lerp|smoothstep)$/.test(name) && c.object.property?.name === "MathUtils") return `util::${name}(${list(n.arguments)})`;
      }
      return weave(n);
    }
    case "MemberExpression": {
      if (n.object.name === "Math") return n.property.name === "PI" ? "PI" : MATHS[n.property.name] ?? "std::" + n.property.name;
      if (n.object.name === "T") return "T::" + n.property.name;
      if (n.object.type === "MemberExpression" && n.object.property.name === "userData" && !n.computed) return gen(n.object.object) + "->" + n.property.name;
      if (n.computed) {
        if (n.object.type === "ArrayExpression") return `util::one({${list(n.object.elements)}}, ${gen(n.property)})`;
        return `${gen(n.object)}[size_t(${gen(n.property)})]`;
      }
      if (n.property.name === "length") return `double(${gen(n.object)}.size())`;
      return gen(n.object) + (pointer(n.object) ? "->" : n.optional ? "?." : ".") + n.property.name;
    }
    case "BinaryExpression": {
      const a = gen(n.left), b = gen(n.right);
      if (n.operator === "%") return `util::mod(${a}, ${b})`;
      if (n.operator === "**") return `std::pow(${a}, ${b})`;
      const whole = (s) => /^\d+$/.test(s);
      const op = n.operator.replace("===", "==").replace("!==", "!=");
      if (["pk", "uk", "in", "us"].includes(n.right.value) && /region/.test(a)) return `${a} ${op} Region::${n.right.value}`;
      if (n.operator === "/" && whole(a) && whole(b)) return `${a}. / ${b}`;
      return weave(n, (s) => s.replace("===", "==").replace("!==", "!="));
    }
    case "AssignmentExpression": {
      if (n.operator === "%=") return `${gen(n.left)} = util::mod(${gen(n.left)}, ${gen(n.right)})`;
      return weave(n);
    }
    case "LogicalExpression": return n.operator === "??" ? `util::orElse(${gen(n.left)}, ${gen(n.right)})` : weave(n);
    case "Identifier":
      if (n.name === "undefined") return "{}";
      return alias.get(n.name) ?? n.name;
    case "Property": return src.slice(n.start, n.end);
    case "Literal":
      if (n.value === null) return "nullptr";
      if (typeof n.value === "string") return n.raw.startsWith("'") ? JSON.stringify(n.value) : n.raw;
      if (n.regex) return "/* regex */ " + JSON.stringify(n.regex.pattern);
      return n.raw;
    case "TemplateLiteral": {
      if (!n.expressions.length && !n.quasis[0].value.raw.includes("\n")) return JSON.stringify(n.quasis[0].value.cooked);
      return n.quasis.map((q, i) => (q.value.raw ? `R"~(${q.value.raw})~"` : i ? "" : `std::string()`) + (n.expressions[i] ? ` + ${gen(n.expressions[i])} + ` : "")).join("").replace(/ \+ $/, "");
    }
    case "VariableDeclarator": return weave(n);
  }
  return weave(n);
}
console.log("// Port of " + file + ".\n" + weave(ast));
