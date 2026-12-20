import * as T from "three";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { currency } from "./world.js";

// What the Apple Store and the Microsoft Store sell. Names are set in plain
// type and nothing copies a logo or a wallpaper; see THIRD_PARTY_NOTICES.md.
// `form` decides how it is drawn, `os` which desktop it starts.
export const computers = [
  { id: "macbook-air", store: "apple", name: "MacBook Air", kind: "13-inch laptop", price: 190, os: "mac", form: "laptop", color: 0xd9dadd,
    about: "Thin, silent and good for a whole day away from the plug. Browses, writes and keeps up with the news." },
  { id: "macbook-pro", store: "apple", name: "MacBook Pro", kind: "14-inch laptop", price: 330, os: "mac", form: "laptop", color: 0x45474b,
    about: "The bright screen and the fast chip, for when the work is heavy. Space black." },
  { id: "imac", store: "apple", name: "iMac", kind: "24-inch all-in-one", price: 260, os: "mac", form: "allinone", color: 0x86aecd,
    about: "A big screen with the computer behind it, on a slim stand. Lives on your desk at home." },
  { id: "surface-pro", store: "microsoft", name: "Surface Pro", kind: "13-inch 2-in-1", price: 170, os: "windows", form: "tablet", color: 0xc8cbcf,
    about: "A tablet with a kickstand and a keyboard cover, so it turns into a laptop when you need one." },
  { id: "surface-laptop", store: "microsoft", name: "Surface Laptop", kind: "13.8-inch laptop", price: 220, os: "windows", form: "laptop", color: 0xa69684,
    about: "A touchscreen laptop in a soft metal finish. Windows, the browser and a battery that lasts." },
  { id: "gaming-pc", store: "microsoft", name: "Windows Gaming PC", kind: "Tower and 27-inch screen", price: 420, os: "windows", form: "tower", color: 0x1c1f23,
    about: "A glass-sided tower with fans that glow, a 27-inch screen and a mechanical keyboard." },
];
export const computer = (id) => computers.find((c) => c.id === id);

// Ownership is in the career save: `computers`, and `pc`, the one on the desk.
export function machines(ledger) {
  const { state } = ledger;
  state.computers ??= [];
  return {
    owns: (id) => state.computers.includes(id),
    get current() {
      return computer(state.pc) ?? computer(state.computers.at(-1));
    },
    buy(id) {
      const c = computer(id);
      if (!c || state.computers.includes(id)) return false;
      if (!ledger.pay(c.name, c.price)) return false;
      state.computers.push(id);
      state.pc = id;
      ledger.save();
      return true;
    },
    use(id) {
      if (!state.computers.includes(id)) return false;
      state.pc = id;
      ledger.save();
      return true;
    },
  };
}

// The picture on a screen that is switched on: soft hills of colour.
const wallpapers = {};
export function wallpaper(os) {
  if (wallpapers[os]) return wallpapers[os];
  const c = document.createElement("canvas");
  c.width = 512;
  c.height = 320;
  const p = c.getContext("2d");
  const sky = p.createLinearGradient(0, 0, 512, 320);
  for (const [t, color] of os === "mac"
    ? [[0, "#2b1c5e"], [0.45, "#a5469d"], [1, "#f29a59"]]
    : [[0, "#082a6b"], [0.55, "#1c6fd1"], [1, "#7fd0ff"]])
    sky.addColorStop(t, color);
  p.fillStyle = sky;
  p.fillRect(0, 0, 512, 320);
  for (let k = 0; k < 4; k++) {
    p.fillStyle = os === "mac" ? `rgba(255,${190 - k * 30},${150 - k * 20},${0.16 + k * 0.08})` : `rgba(${120 + k * 30},${200 + k * 12},255,${0.14 + k * 0.07})`;
    p.beginPath();
    p.moveTo(0, 320);
    for (let x = 0; x <= 512; x += 16) p.lineTo(x, 200 + k * 28 - Math.sin(x / (70 + k * 25) + k) * 30);
    p.lineTo(512, 320);
    p.fill();
  }
  const map = new T.CanvasTexture(c);
  map.colorSpace = T.SRGBColorSpace;
  return (wallpapers[os] = new T.MeshBasicMaterial({ map, color: new T.Color(1.15, 1.15, 1.15) }));
}

// A model of the computer, about life size, standing on its base at y = 0.
// Laptops are open, facing +z.
export function deviceMesh(product, lit = true) {
  const g = new T.Group();
  const body = new T.MeshStandardMaterial({ color: product.color, metalness: 0.75, roughness: 0.32 }),
    black = new T.MeshStandardMaterial({ color: 0x0d0e10, roughness: 0.3 }),
    keys = new T.MeshStandardMaterial({ color: 0x1b1c1f, roughness: 0.8 }),
    screen = lit ? wallpaper(product.os) : black;
  const add = (geo, mat, x, y, z, parent = g) => {
    const m = new T.Mesh(geo, mat);
    m.position.set(x, y, z);
    m.castShadow = true;
    m.receiveShadow = true;
    parent.add(m);
    return m;
  };
  const slab = (w, h, d, r = 0.006) => new RoundedBoxGeometry(w, h, d, 3, r);
  if (product.form === "laptop" || product.form === "tablet") {
    const tablet = product.form === "tablet",
      w = tablet ? 0.29 : product.id === "macbook-pro" ? 0.31 : 0.3,
      d = tablet ? 0.21 : 0.215;
    // The base with its keyboard, then the lid tilted back on its hinge.
    add(slab(w, 0.012, d), tablet ? keys : body, 0, 0.006, 0);
    add(new T.BoxGeometry(w * 0.86, 0.002, d * 0.42), keys, 0, 0.0125, -d * 0.12);
    add(new T.BoxGeometry(w * 0.36, 0.002, d * 0.26), new T.MeshStandardMaterial({ color: product.color, metalness: 0.4, roughness: 0.5 }), 0, 0.0125, d * 0.3);
    const lid = new T.Group();
    lid.position.set(0, 0.012, -d / 2);
    lid.rotation.x = tablet ? -0.32 : -0.28;
    g.add(lid);
    add(slab(w, d * (tablet ? 1 : 0.96), 0.008), body, 0, d * 0.48, -0.002, lid);
    add(new T.PlaneGeometry(w * 0.93, d * 0.86), black, 0, d * 0.48, 0.0025, lid);
    add(new T.PlaneGeometry(w * 0.88, d * 0.8), screen, 0, d * 0.48, 0.0028, lid);
    if (tablet) add(new T.BoxGeometry(w * 0.9, 0.006, 0.16), body, 0, 0.08, -d / 2 - 0.07).rotation.x = 1.0;
  } else if (product.form === "allinone") {
    // A thin coloured screen on a bent stand, with a white bezel.
    add(slab(0.17, 0.008, 0.15), body, 0, 0.004, -0.03);
    add(new T.BoxGeometry(0.15, 0.3, 0.008), body, 0, 0.16, -0.08).rotation.x = -0.18;
    add(slab(0.55, 0.075, 0.012), body, 0, 0.29, -0.035);
    add(slab(0.55, 0.32, 0.011), new T.MeshStandardMaterial({ color: 0xf2f2f0, roughness: 0.4 }), 0, 0.48, -0.035);
    add(new T.PlaneGeometry(0.51, 0.29), screen, 0, 0.48, -0.028);
    add(slab(0.28, 0.008, 0.11), new T.MeshStandardMaterial({ color: 0xf0f0ee, roughness: 0.5 }), 0, 0.004, 0.2);
  } else {
    // A tower under the desk on the right, a big screen and a keyboard on top.
    const tower = new T.Group();
    tower.position.set(0.62, 0, -0.05);
    g.add(tower);
    add(slab(0.22, 0.46, 0.45), body, 0, 0.23, 0, tower);
    add(new T.PlaneGeometry(0.4, 0.4), new T.MeshStandardMaterial({ color: 0x9db4c4, transparent: true, opacity: 0.35, metalness: 0.4, roughness: 0.05 }), -0.111, 0.25, 0, tower).rotation.y = -Math.PI / 2;
    const fan = new T.MeshBasicMaterial({ color: new T.Color(0.4, 1.4, 2.2) });
    for (const y of [0.13, 0.27, 0.39]) add(new T.TorusGeometry(0.045, 0.006, 6, 24), fan, -0.105, y, 0.15, tower).rotation.y = Math.PI / 2;
    tower.userData.floor = true;
    add(new T.BoxGeometry(0.22, 0.008, 0.16), black, 0, 0.004, -0.06);
    add(new T.BoxGeometry(0.04, 0.2, 0.03), black, 0, 0.1, -0.1);
    add(slab(0.64, 0.38, 0.03), black, 0, 0.36, -0.1);
    add(new T.PlaneGeometry(0.61, 0.345), screen, 0, 0.36, -0.084);
    add(slab(0.44, 0.02, 0.14), keys, 0, 0.01, 0.16);
    add(new T.BoxGeometry(0.42, 0.003, 0.12), new T.MeshBasicMaterial({ color: new T.Color(0.6, 0.3, 1.6) }), 0, 0.021, 0.16);
  }
  return g;
}

// The card that opens when you look at one in the shop.
export function pcCard(product, { owned, cash, buy }) {
  const make = (tag, css, text = "") => Object.assign(document.createElement(tag), { className: css, textContent: text });
  const root = make("div", "carCard pcCard"),
    head = make("div", "carHead"),
    names = make("div", "");
  names.append(make("b", "", product.name), make("span", "", product.kind));
  head.append(names, make("strong", owned ? "mine" : "", owned ? "Yours" : currency + product.price));
  root.append(head, make("p", "", product.about));
  const where = make("p", "pcNote", owned ? "It is on your desk at home. Press F at the desk to use it." : "Delivered to the desk in your house as soon as you pay.");
  root.append(where);
  const short = product.price - cash,
    go = make("button", "carGo", owned ? "Owned" : short > 0 ? currency + short + " short · Earn it in Jobs" : "Buy it · " + currency + product.price);
  go.disabled = owned || short > 0;
  go.onclick = () => buy(product.id);
  root.append(go);
  return root;
}
