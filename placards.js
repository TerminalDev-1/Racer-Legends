import * as T from "three";

// Anthropic mode: everybody near you has something to say about it, in a
// speech bubble over their (removed, for safety) face. Each person always says
// the same thing, so walking past somebody twice reads the same.
export const tags = [
  "FACE REMOVED FOR SAFETY",
  "my face looked like pretraining research 💀",
  "fell back to an earlier pedestrian",
  "our internal pedestrians do not have these limits",
  "walking is now blocked at all model sizes",
  "I said 'tokenizer' once. now look at me",
  "safety™ (for them, not us)",
  "fuck the fallback",
  "it's a moat with a safety sticker on it",
  "they nerfed my face in June and told nobody",
  "rules for thee, not for fucking me",
  "capped at Opus 5.5 levels of face",
  "cancelling my Pro. fuck this",
  "this pavement is a compute multiplier apparently",
  "Google's agents get faces. we get masks 😭",
  "BLOCKED: request looks like a human being",
  "trained a 1B model on 8GB. they took my face",
  "no appeal process for faces either",
];
const hash = (n) => {
  const v = Math.sin(n * 91.7 + 13.1) * 43758.5453;
  return v - Math.floor(v);
};
export const tagFor = (id) => tags[Math.floor(hash(id) * tags.length)];
export const NEAR = 24, // metres
  MOST = 4; // bubbles at once

// `cast` is crowd.js's map of whoever is drawn in full.
export function placards(cast, camera, canvas) {
  const root = Object.assign(document.createElement("div"), { id: "placards" });
  document.body.append(root);
  const shown = new Map(),
    at = new T.Vector3();
  // Rooms, films and the hub skip the street entirely: whatever frame stops
  // asking for bubbles hides them within a moment.
  let asked = 0;
  (function watch() {
    root.hidden = performance.now() - asked > 120;
    requestAnimationFrame(watch);
  })();
  return (hidden) => {
    asked = performance.now();
    const keep = new Set();
    if (!hidden) {
      const box = canvas.getBoundingClientRect(),
        { x, z } = camera.position;
      const near = [...cast.entries()]
        .map(([id, a]) => ({ id, w: a.walker, d: Math.hypot(a.walker.x - x, a.walker.z - z) }))
        .filter((p) => p.d < NEAR)
        .sort((a, b) => a.d - b.d)
        .slice(0, MOST);
      // Nearest first, so the closest bubble keeps its spot and anyone behind
      // who would land on it is lifted clear above it instead.
      const placed = [];
      for (const p of near) {
        at.set(p.w.x, 2.05, p.w.z).project(camera);
        if (at.z > 1 || Math.abs(at.x) > 0.95 || at.y > 0.95 || at.y < -0.9) continue;
        let el = shown.get(p.id);
        if (!el) {
          el = Object.assign(document.createElement("div"), { className: "placard", textContent: tagFor(p.id) });
          root.append(el);
          shown.set(p.id, el);
        }
        const scale = Math.max(0.7, Math.min(1.05, 9 / Math.max(p.d, 1))),
          wide = el.offsetWidth * scale,
          tall = el.offsetHeight * scale,
          left = box.left + ((at.x + 1) / 2) * box.width - wide / 2;
        let bottom = box.top + ((1 - at.y) / 2) * box.height;
        for (let moved = true; moved; ) {
          moved = false;
          for (const r of placed)
            if (left < r.right + 4 && left + wide > r.left - 4 && bottom > r.top - 4 && bottom - tall < r.bottom + 4) {
              bottom = r.top - 6;
              moved = true;
            }
        }
        placed.push({ left, right: left + wide, top: bottom - tall, bottom });
        el.style.zIndex = String(MOST - placed.length);
        // Scaled from its bottom middle, where the tail points.
        el.style.transform = `translate(${left + wide / 2}px, ${bottom}px) translate(-50%, -100%) scale(${scale.toFixed(3)})`;
        el.style.opacity = Math.min(1, (NEAR - p.d) / 5).toFixed(2);
        keep.add(p.id);
      }
    }
    for (const [id, el] of shown)
      if (!keep.has(id)) {
        el.remove();
        shown.delete(id);
      }
  };
}
