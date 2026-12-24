// Copies the shader code out of the original JavaScript into C++ headers, word
// for word, so both games are lit and coloured by the same formulas.
//   node native/tools/glsl.mjs
// A value the original fills in while running stays behind as @{...}.
import { readFileSync, writeFileSync } from "node:fs";
const root = new URL("../../", import.meta.url), out = new URL("../src/glsl/", import.meta.url);
// The names of the text blocks in each file, in order. A dash skips one.
const files = {
  weather: ["skyShader"],
  clouds: ["panorama", "shapes", "march"],
  facade: ["lampLight", "noise", "facadeVertex", "facadeFragmentHead", "facadeFragment", "masonryVertex", "masonryHead", "masonryColor", "masonryLight"],
  mirrors: ["streetMirror", "polishPars", "polishMaps", "polishFlakes"],
  effects: ["roadColor", "roadNormal", "roadLights", "roadOpaque"],
  greenery: ["swayVertex", "crownColor", "crownLight"],
  terrain: ["landNoise", "landColor"],
  grass: ["bladeVertex", "bladeColor"],
  rain: ["dropVertex", "dropFragment", "splashVertex", "splashFragment"],
  water: ["seaVertex", "seaFragment"],
  wreck: ["crumple", "bendHere", "tornGlass", "tornMetal", "creases", "puffVertex", "puffFragment"],
  fabric: ["personTools", "personVertexHead", "personVertex", "-", "-", "skinColor", "eyeColor", "hairColor", "hairBump", "clothHead", "clothColor"],
  "flight-sky": ["deckVertex", "deckShared", "deckVolume", "deckComposite"],
  fleet: ["discVertex", "discFragment", "sprayColor", "bubbleColor", "wakeFragment", "shaftVertex", "shaftFragment", "siltColor"],
  cinema: ["passVertex", "shrink", "grow", "ray", "settle", "contact", "grade", "gradeVertex", "present"],
};
function blocks(text) {
  const found = [];
  let i = 0;
  // Returns the block that starts after the backtick at i.
  function block() {
    let s = "";
    for (i++; text[i] !== "`"; i++) {
      if (text[i] === "\\") s += text[i] + text[++i];
      else if (text[i] === "$" && text[i + 1] === "{") {
        const from = (i += 2);
        for (let depth = 1; ; i++) {
          if (text[i] === "`") block();
          else if (text[i] === "{") depth++;
          else if (text[i] === "}" && !--depth) break;
        }
        s += "@{" + text.slice(from, i) + "}";
      } else s += text[i];
    }
    return s;
  }
  for (; i < text.length; i++) {
    const c = text[i];
    if (c === "/" && text[i + 1] === "/") i = text.indexOf("\n", i);
    else if (c === '"' || c === "'") while (text[++i] !== c) text[i] === "\\" && i++;
    else if (c === "`") {
      const s = block();
      if (s.length > 60 && /[;{]/.test(s)) found.push(s);
    }
  }
  return found;
}
for (const [file, names] of Object.entries(files)) {
  const found = blocks(readFileSync(new URL(file + ".js", root), "utf8"));
  if (process.argv[2] === "list" || found.length < names.length) {
    console.log(file, found.length, "blocks for", names.length, "names");
    found.forEach((s, i) => console.log("  ", names[i], "|", s.trim().slice(0, 90).replaceAll("\n", "⏎")));
  }
  let text = `#pragma once\n// Copied from ${file}.js by tools/glsl.mjs. Change it there.\nnamespace glsl {\n`;
  names.forEach((name, i) => (text += name === "-" ? "" : `inline constexpr const char* ${name} = R"~(${(found[i] ?? "").replaceAll("\r", "")})~";\n`));
  writeFileSync(new URL(file + ".hpp", out), text + "}\n");
}
