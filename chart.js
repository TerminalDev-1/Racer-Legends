import { cityEast, links } from "./network.js";
import { circuit, estate, yards } from "./districts.js";
import { bridges, EAST, WEST, wick } from "./river.js";
import { block, grids, parkAt, zone } from "./navigation.js";

// The little map in the corner, turned the way you are heading, with the name
// of the street underneath. Everybody has it except the officer,
// whose dashboard already has a better one.
const REACH = 210, // metres from the middle to the top of the map
  EVERY = 60; // ms between two drawings
export function chart(tint) {
  const box = document.getElementById("chart"),
    canvas = box.querySelector("canvas"),
    plate = document.getElementById("street"),
    c = canvas.getContext("2d");
  const W = canvas.width,
    H = canvas.height,
    scale = (H * 0.62) / REACH;
  let last = 0,
    turn = null;
  // The roads never change, so they are traced once, in metres.
  const crossings = new Path2D(),
    motorways = new Path2D(),
    track = new Path2D();
  for (const { z } of bridges) {
    crossings.moveTo(-240, z);
    crossings.lineTo(0, z);
  }
  for (const { nodes } of links) nodes.forEach(({ x, z }, i) => motorways[i ? "lineTo" : "moveTo"](x, z));
  for (let s = 0; s <= circuit.length; s += 10) {
    const p = circuit.at(s);
    track[s ? "lineTo" : "moveTo"](p.x, p.z);
  }
  track.closePath();
  const route = "#1b74ee";

  // `me` is {x, z, yaw}; `marks` holds {x, z, kind, text}.
  return function draw(me, { nav, marks, room }) {
    const now = performance.now();
    if (now - last < EVERY) return;
    last = now;
    const said = room || zone(me)?.name || "",
      name = said && said[0].toUpperCase() + said.slice(1);
    if (plate.textContent !== name) plate.textContent = name;
    plate.hidden = !name;
    if (!box.offsetParent) return;
    const gap = turn === null ? 0 : Math.atan2(Math.sin(me.yaw - turn), Math.cos(me.yaw - turn));
    turn = turn === null || Math.abs(gap) > 2.6 ? me.yaw : turn + gap * 0.22;
    c.setTransform(1, 0, 0, 1, 0, 0);
    c.fillStyle = "#b9d8ae";
    c.fillRect(0, 0, W, H);
    const cos = Math.cos(turn) * scale,
      sin = Math.sin(turn) * scale,
      ox = W / 2,
      oy = H * 0.64;
    // The city turns, the car stays.
    c.setTransform(cos, sin, -sin, cos, ox - (me.x * cos - me.z * sin), oy - (me.x * sin + me.z * cos));
    c.fillStyle = "#86c6ec";
    c.fillRect(WEST, me.z - 700, EAST - WEST, 1400);
    if (!wick) c.fillRect(-2400, me.z - 700, 2400 + WEST + 1, 1400);
    const near = 420,
      // Light falls from the top of the map, however it is turned: the side of
      // a raised block shows a few pixels further down.
      deep = 5 / (scale * scale),
      sx = sin * deep,
      sz = cos * deep;
    const raised = (x, z, size, top, side) => {
      c.fillStyle = side;
      c.fillRect(x + sx, z + sz, size, size);
      c.fillStyle = top;
      c.fillRect(x, z, size, size);
    };
    for (const g of grids) {
      if (me.x < g.west - near || me.x > g.east + near || me.z < g.north - near || me.z > g.south + near) continue;
      // The streets are what is left between the blocks.
      c.fillStyle = "#ffffff";
      c.fillRect(g.west - 14, g.north - 14, g.east - g.west + 28, g.south - g.north + 28);
      for (let x = Math.max(g.west, Math.floor((me.x - near) / block) * block); x < Math.min(g.east, me.x + near); x += block)
        for (let z = Math.max(g.north, Math.floor((me.z - near) / block) * block); z < Math.min(g.south, me.z + near); z += block) {
          if (x < g.west || z < g.north) continue;
          const park = parkAt(x + block / 2, z + block / 2);
          raised(x + 12, z + 12, block - 24, park ? "#a5d69c" : "#d5dde1", park ? "#6ea367" : "#97a5ad");
        }
    }
    c.fillStyle = "#f0d9a4";
    for (const y of yards) if (Math.abs(y.x - me.x) < near && Math.abs(y.z - me.z) < near) c.fillRect(y.x - 46, y.z - 46, 92, 92);
    c.lineJoin = c.lineCap = "round";
    const line = (path, width, color) => {
      c.lineWidth = width;
      c.strokeStyle = color;
      c.stroke(path);
    };
    // Bridges have no blocks beside them, so they need drawing.
    line(crossings, 24, "#97a5ad");
    line(crossings, 19, "#ffffff");
    if (me.x > cityEast - near || me.x < -200 || Math.abs(me.z - estate.north) > 900) {
      line(motorways, 28, "#2a5fa8");
      line(motorways, 21, "#5f97de");
    }
    if (me.z > estate.north - near) {
      line(track, 23, "#d8281e");
      line(track, 15, "#ffffff");
    }
    if (nav) {
      const way = new Path2D();
      way.moveTo(me.x, me.z);
      for (const p of nav.path) if (p.s > nav.s) way.lineTo(p.x, p.z);
      line(way, 20, "#ffffff");
      line(way, 14, route);
    }
    c.setTransform(1, 0, 0, 1, 0, 0);
    for (const m of marks) {
      const dx = m.x - me.x,
        dz = m.z - me.z;
      let x = ox + dx * cos - dz * sin,
        y = oy + dx * sin + dz * cos;
      const pad = 20,
        out = x < pad || x > W - pad || y < pad || y > H - pad;
      if (out) {
        // What matters waits at the edge, the rest stays off the map.
        if (!m.keep) continue;
        const k = Math.min(...[[x - ox, ox - pad], [y - oy, y < oy ? oy - pad : H - pad - oy]].map(([d, room]) => (d ? room / Math.abs(d) : Infinity)));
        x = ox + (x - ox) * k;
        y = oy + (y - oy) * k;
      }
      c.beginPath();
      if (m.kind === "police") c.roundRect(x - 9, y - 9, 18, 18, 4);
      else c.arc(x, y, m.kind === "goal" ? 13 : 11, 0, Math.PI * 2);
      c.fillStyle = "#fff";
      c.shadowColor = "#0b1216a0";
      c.shadowBlur = 5;
      c.shadowOffsetY = 3;
      c.fill();
      c.shadowColor = "transparent";
      c.beginPath();
      if (m.kind === "police") c.roundRect(x - 6.5, y - 6.5, 13, 13, 2.5);
      else c.arc(x, y, m.kind === "goal" ? 9.5 : 7.5, 0, Math.PI * 2);
      c.fillStyle = m.kind === "police" ? (now % 700 < 350 ? "#e5352b" : "#2f74ff") : m.kind === "goal" ? "#e5352b" : m.kind === "home" ? "#111413" : tint;
      c.fill();
    }
    // You, always pointing the way you are going.
    c.translate(ox, oy);
    c.rotate(turn - me.yaw);
    c.beginPath();
    c.moveTo(0, -20);
    c.lineTo(15, 16);
    c.lineTo(0, 8);
    c.lineTo(-15, 16);
    c.closePath();
    c.lineWidth = 9;
    c.strokeStyle = "#fff";
    c.shadowColor = "#0b1216a0";
    c.shadowBlur = 7;
    c.shadowOffsetY = 4;
    c.stroke();
    c.shadowColor = "transparent";
    c.fillStyle = "#e2352a";
    c.fill();
  };
}
