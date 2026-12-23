// Unpacks the fonts of the interface from the web's format into plain TrueType,
// which engine/font.cpp can read.
//   node native/tools/fonts.mjs
import { readFileSync, writeFileSync } from "node:fs";
import { inflateSync } from "node:zlib";
const root = new URL("../../", import.meta.url), out = new URL("../assets/fonts/", import.meta.url);
for (const family of ["barlow", "barlow-condensed"]) {
  for (const weight of [600, 700, 800]) {
    const woff = readFileSync(new URL(`node_modules/@fontsource/${family}/files/${family}-latin-${weight}-normal.woff`, root));
    const count = woff.readUInt16BE(12), head = Buffer.alloc(12 + 16 * count), parts = [head];
    let at = head.length;
    head.writeUInt32BE(woff.readUInt32BE(4), 0);
    head.writeUInt16BE(count, 4);
    for (let i = 0; i < count; i++) {
      const e = 44 + i * 20, from = woff.readUInt32BE(e + 4), packed = woff.readUInt32BE(e + 8), size = woff.readUInt32BE(e + 12);
      let table = woff.subarray(from, from + packed);
      if (packed < size) table = inflateSync(table);
      woff.copy(head, 12 + i * 16, e, e + 4);
      woff.copy(head, 16 + i * 16, e + 16, e + 20);
      head.writeUInt32BE(at, 20 + i * 16);
      head.writeUInt32BE(size, 24 + i * 16);
      parts.push(table, Buffer.alloc(-size & 3));
      at += size + (-size & 3);
    }
    writeFileSync(new URL(`${family}-${weight}.ttf`, out), Buffer.concat(parts));
  }
  writeFileSync(new URL(`${family}-license.txt`, out), readFileSync(new URL(`node_modules/@fontsource/${family}/LICENSE`, root)));
}
