import { patrolcar } from "./patrolcar.js";
import { region } from "./world.js";
import { streetShapes } from "./streetcars.js";

// Every car you can own. `top` is in mph; `go`, `grip` and `stop` multiply how
// hard it accelerates, turns and brakes; `soft` is how badly a crash bends it.
// `spec` is the body: see bodywork.js for the rows and the cabin.
export const models = [
  {
    id: "vantor", name: "Vantor S", kind: "Electric grand tourer", price: 0, gift: true,
    top: 248, go: 1.45, grip: 1.12, stop: 1.15, soft: 1, eye: 0.04, sound: { pitch: 2.1, electric: true },
    about: "Silent, huge shove off the line, glued to the road.",
    colors: [["Glacier blue", 0x2f7fc4], ["Pearl white", 0xe9ecee], ["Graphite", 0x2c3036], ["Signal green", 0x3fae52], ["Garnet", 0x7a1526]],
    spec: {
      floor: 0.15, hub: 0.355, radius: 0.4, arches: [-1.46, 1.42],
      rows: [
        [-2.42, 0.72, 0.46, 0.5], [-2.32, 0.87, 0.58, 0.62], [-1.95, 0.95, 0.73, 0.75], [-1.46, 0.975, 0.84, 0.83], [-0.85, 0.965, 0.87, 0.9],
        [0.3, 0.96, 0.89, 0.93], [1.15, 0.995, 0.94, 0.96], [1.7, 1.0, 0.95, 0.97], [2.15, 0.95, 0.9, 0.92], [2.32, 0.86, 0.82, 0.83],
      ],
      cabin: [
        [-1.2, 0.86, 0.865, 0.77, 0.66], [-0.68, 0.88, 1.14, 0.83, 0.64], [-0.18, 0.89, 1.3, 0.845, 0.62], [0.35, 0.9, 1.335, 0.845, 0.61],
        [1.0, 0.93, 1.25, 0.81, 0.58], [1.98, 0.94, 0.965, 0.7, 0.52],
      ],
      roof: [-0.2, 0.98], pillars: [[0.4, 0.49]],
    },
    look: { wheel: [0.355, 0.27, 14], lamps: "blade", tail: "bar", closed: true, glassRoof: true, lip: true },
  },
  {
    id: "legend", name: "Legend R1", kind: "Mid-engine supercar", price: 0,
    top: 302, go: 1, grip: 1, stop: 1, soft: 1, eye: 0, sound: { pitch: 1 },
    about: "The one you started with. Loud, orange, 302 mph.",
    colors: [["Legend orange", 0xff5a00], ["Sulphur yellow", 0xf2c200], ["Racing red", 0xc01616], ["Midnight", 0x14161b], ["Ice white", 0xe6e9ea]],
  },
  {
    id: "pike", name: "Pike Rally", kind: "All-wheel-drive hot hatch", price: 350,
    top: 168, go: 1.05, grip: 1.32, stop: 1.2, soft: 0.9, eye: 0.14, sound: { pitch: 1.22 },
    about: "Small, angry, turns on a coin.",
    colors: [["Stage blue", 0x1c4fc0], ["White", 0xeceeee], ["Forest yellow", 0xe8d02a], ["Ember red", 0xc2281d], ["Slate", 0x50585f]],
    spec: {
      floor: 0.2, hub: 0.345, radius: 0.4, arches: [-1.36, 1.36],
      rows: [
        [-2.22, 0.76, 0.6, 0.65], [-2.1, 0.9, 0.72, 0.76], [-1.6, 0.98, 0.85, 0.88], [-0.9, 0.93, 0.93, 0.96], [0.4, 0.925, 0.96, 0.99],
        [1.36, 0.985, 0.99, 1.0], [1.95, 0.92, 0.96, 0.97], [2.12, 0.84, 0.9, 0.9],
      ],
      cabin: [
        [-1.08, 0.93, 0.935, 0.77, 0.67], [-0.55, 0.95, 1.27, 0.84, 0.65], [-0.1, 0.96, 1.46, 0.85, 0.64], [0.55, 0.97, 1.5, 0.85, 0.63],
        [1.55, 0.98, 1.42, 0.83, 0.62], [2.02, 0.98, 1.02, 0.8, 0.66],
      ],
      roof: [-0.1, 1.6], pillars: [[0.32, 0.42], [1.3, 1.58]],
    },
    look: { wheel: [0.345, 0.25, 6], rim: 0xf1f3f3, lamps: "wide", tail: "blocks", grille: true, spoiler: "roof", stripe: 0xf4f5f5, scoop: true, flares: true, pipes: [-0.42, 0.42] },
  },
  {
    id: "brute", name: "Brute V8", kind: "Muscle coupé", price: 650,
    top: 212, go: 1.28, grip: 0.8, stop: 0.9, soft: 0.8, eye: 0.14, sound: { pitch: 0.72 },
    about: "All engine. Corners are your problem.",
    colors: [["Plum", 0x5a1d6b], ["Tar black", 0x121316], ["Cherry", 0xa5121a], ["Moss", 0x3c5a2c], ["Butter", 0xe5c765]],
    spec: {
      floor: 0.19, hub: 0.36, radius: 0.42, arches: [-1.48, 1.4],
      rows: [
        [-2.42, 0.86, 0.66, 0.7], [-2.34, 0.94, 0.78, 0.82], [-1.7, 0.985, 0.88, 0.92], [-0.8, 0.965, 0.91, 0.965], [0.4, 0.965, 0.93, 0.97],
        [1.35, 1.03, 1.0, 1.01], [1.95, 1.0, 0.98, 1.0], [2.3, 0.93, 0.92, 0.93],
      ],
      cabin: [
        [-0.82, 0.94, 0.945, 0.79, 0.67], [-0.34, 0.95, 1.2, 0.84, 0.65], [0.06, 0.96, 1.35, 0.85, 0.63], [0.6, 0.97, 1.37, 0.85, 0.62],
        [1.1, 0.99, 1.24, 0.82, 0.58], [1.9, 1.0, 1.025, 0.72, 0.56],
      ],
      roof: [0.04, 0.95], pillars: [[0.62, 0.95]],
    },
    look: { wheel: [0.36, 0.3, 5], lamps: "quad", tail: "blocks", grille: "wide", spoiler: "duck", stripe: 0xeeeeea, hood: true, pipes: [-0.62, -0.48, 0.48, 0.62] },
  },
  {
    id: "fenland", name: "Fenland 4x4", kind: "Off-roader", price: 900,
    top: 138, go: 0.78, grip: 0.95, stop: 0.95, soft: 0.45, eye: 0.4, sound: { pitch: 0.8 },
    about: "Built like a bank vault. Shrugs off crashes.",
    colors: [["Reed green", 0x4a5d3c], ["Sand", 0xc2a878], ["Storm grey", 0x6a737a], ["Expedition white", 0xe8e6dd], ["Rust", 0x8f3d1f]],
    spec: {
      floor: 0.36, hub: 0.42, radius: 0.5, arches: [-1.42, 1.38],
      rows: [
        [-2.3, 0.93, 0.98, 1.02], [-2.24, 0.96, 1.04, 1.07], [-1.2, 0.975, 1.08, 1.1], [0.5, 0.975, 1.1, 1.12], [2.08, 0.975, 1.1, 1.12], [2.18, 0.955, 1.07, 1.09],
      ],
      cabin: [
        [-0.98, 1.08, 1.09, 0.88, 0.81], [-0.74, 1.1, 1.58, 0.91, 0.81], [-0.56, 1.11, 1.84, 0.91, 0.8], [0.4, 1.12, 1.89, 0.91, 0.8],
        [1.92, 1.12, 1.87, 0.91, 0.8], [2.12, 1.12, 1.36, 0.9, 0.8],
      ],
      roof: [-0.56, 1.98], pillars: [[0.16, 0.28], [1.12, 1.24], [1.78, 1.98]],
    },
    look: { wheel: [0.42, 0.28, 6], rim: 0x3a3f43, lamps: "round", tail: "stack", grille: "slats", rack: true, spare: true, bull: true, flares: true },
  },
  {
    id: "bramley", name: "Bramley '62", kind: "Classic coupé", price: 1200,
    top: 134, go: 0.8, grip: 0.92, stop: 0.8, soft: 1.15, eye: 0.02, sound: { pitch: 0.9 },
    about: "Wire wheels, chrome bumpers, turns every head.",
    colors: [["British green", 0x11402c], ["Old cream", 0xe7dcc0], ["Oxblood", 0x6a1119], ["Silver birch", 0xb4babd], ["Powder blue", 0x8fb4c8]],
    spec: {
      floor: 0.2, hub: 0.345, radius: 0.39, arches: [-1.38, 1.3],
      rows: [
        [-2.24, 0.42, 0.52, 0.6], [-2.14, 0.64, 0.64, 0.74], [-1.7, 0.83, 0.8, 0.86], [-1.2, 0.87, 0.87, 0.91], [-0.5, 0.83, 0.82, 0.91], [0.4, 0.83, 0.82, 0.9],
        [1.2, 0.89, 0.9, 0.91], [1.75, 0.83, 0.8, 0.84], [2.16, 0.6, 0.6, 0.66], [2.24, 0.44, 0.52, 0.56],
      ],
      cabin: [
        [-0.62, 0.85, 0.855, 0.7, 0.6], [-0.22, 0.86, 1.12, 0.74, 0.57], [0.1, 0.86, 1.24, 0.75, 0.55], [0.5, 0.86, 1.25, 0.75, 0.54],
        [1.0, 0.87, 1.1, 0.7, 0.48], [1.62, 0.85, 0.86, 0.5, 0.38],
      ],
      roof: [0.04, 0.72], pillars: [[0.55, 0.72]],
    },
    look: { wheel: [0.345, 0.19, 24], rim: 0xe3e8ea, lamps: "round", small: true, tail: "round", grille: "oval", chrome: true, pipes: [-0.36, -0.28] },
  },
  {
    id: "apex", name: "Apex R", kind: "Track hypercar", price: 2000,
    top: 302, go: 1.6, grip: 1.45, stop: 1.4, soft: 1.2, eye: -0.04, sound: { pitch: 1.35 },
    about: "A race car somebody forgot to keep off the road.",
    colors: [["Acid lime", 0xb7f02c], ["Carbon", 0x16181b], ["Arctic", 0xe9eef0], ["Flame", 0xff6a13], ["Cobalt", 0x1638b8]],
    spec: {
      floor: 0.11, hub: 0.365, radius: 0.41, arches: [-1.5, 1.46],
      rows: [
        [-2.43, 0.84, 0.3, 0.34], [-2.34, 0.96, 0.42, 0.44], [-1.95, 1.04, 0.68, 0.56], [-1.5, 1.06, 0.83, 0.62], [-1.0, 0.98, 0.74, 0.7],
        [0, 0.95, 0.7, 0.78], [0.8, 1.0, 0.78, 0.83], [1.46, 1.08, 0.91, 0.85], [2.0, 1.07, 0.88, 0.82], [2.3, 1.02, 0.8, 0.77],
      ],
      cabin: [
        [-1.2, 0.66, 0.665, 0.6, 0.5], [-0.72, 0.71, 0.97, 0.67, 0.47], [-0.22, 0.74, 1.13, 0.68, 0.45], [0.3, 0.76, 1.12, 0.64, 0.42],
        [1.0, 0.8, 0.97, 0.5, 0.32], [1.75, 0.83, 0.85, 0.34, 0.22],
      ],
      roof: [-0.25, 0.5], pillars: [[0.38, 0.6]],
    },
    look: { wheel: [0.365, 0.33, 8], rim: 0x1c1e21, lamps: "blade", tail: "bar", spoiler: "wing", fin: true, splitter: true, pipes: [-0.1, 0.1] },
  },
];
// Cars that turn up but are never for sale: the taxi and the smuggler's van.
const cab = { uk: [0x15171a], us: [0xf0b21a], pk: [0xe9c53a], in: [0x17181a, 0xf2b90c] }[region];
export const hired = [
  {
    id: "taxi", name: "Taxi", top: 90, go: 1, grip: 1, stop: 1, soft: 1, eye: 0.1, sound: { pitch: 0.95 },
    colors: [["Taxi", cab[0]]],
    spec: {
      floor: 0.2, hub: 0.335, radius: 0.385, arches: [-1.42, 1.4],
      rows: [
        [-2.32, 0.82, 0.66, 0.7], [-2.22, 0.92, 0.78, 0.82], [-1.42, 0.955, 0.88, 0.91], [-0.5, 0.935, 0.92, 0.945], [0.6, 0.935, 0.93, 0.95],
        [1.4, 0.955, 0.94, 0.96], [2.12, 0.92, 0.91, 0.94], [2.28, 0.84, 0.85, 0.87],
      ],
      cabin: [
        [-0.96, 0.9, 0.91, 0.78, 0.7], [-0.46, 0.92, 1.26, 0.84, 0.67], [-0.1, 0.93, 1.46, 0.85, 0.66], [0.6, 0.94, 1.5, 0.85, 0.65],
        [1.15, 0.94, 1.42, 0.83, 0.64], [1.74, 0.94, 0.98, 0.75, 0.6],
      ],
      roof: [-0.1, 1.12], pillars: [[0.3, 0.42], [1.05, 1.2]],
    },
    look: { wheel: [0.335, 0.21, 10], rim: 0xb9bec2, lamps: "round", tail: "blocks", grille: "wide", band: cab[1] ?? 0x16181b, sign: "TAXI" },
  },
  {
    id: "van", name: "Van", top: 90, go: 1, grip: 1, stop: 1, soft: 1, eye: 0.5, sound: { pitch: 0.7 },
    colors: [["Grey", 0x3a3f45]],
    spec: {
      floor: 0.26, hub: 0.36, radius: 0.42, arches: [-1.62, 1.62],
      rows: [
        [-2.52, 0.86, 0.84, 0.9], [-2.44, 0.94, 0.96, 1.02], [-1.62, 0.985, 1.07, 1.11], [0, 0.985, 1.11, 1.14], [2.5, 0.985, 1.11, 1.14], [2.6, 0.965, 1.07, 1.1],
      ],
      cabin: [
        [-1.82, 1.08, 1.09, 0.92, 0.85], [-1.3, 1.1, 1.72, 0.94, 0.85], [-0.98, 1.11, 2.08, 0.95, 0.85], [-0.1, 1.12, 2.2, 0.955, 0.86],
        [2.38, 1.12, 2.2, 0.955, 0.86], [2.56, 1.12, 1.5, 0.945, 0.86],
      ],
      roof: [-0.98, 2.42], pillars: [[-0.2, 2.42]],
    },
    look: { wheel: [0.36, 0.23, 6], rim: 0x8b9094, lamps: "wide", tail: "stack", grille: true, rack: false, flares: true },
  },
];
// A car taken off the street keeps the body and the paint it had in traffic,
// and drives like the nearest car of that kind. Traffic comes in four shapes.
const STREET = { suv: "fenland", sedan: "taxi", hatch: "pike", van: "van" };
const LOOKS = {
  sedan: { wheel: [0.33, 0.21, 10], rim: 0xb9bec2, lamps: "round", tail: "blocks", grille: "wide" },
  hatch: { wheel: [0.33, 0.22, 7], rim: 0xc2c6ca, lamps: "blade", tail: "bar" },
  suv: { wheel: [0.33, 0.24, 6], rim: 0x8b9094, lamps: "wide", tail: "stack", grille: true },
  van: { wheel: [0.33, 0.23, 6], rim: 0x8b9094, lamps: "wide", tail: "stack", grille: true },
};
export const stolen = { id: "stolen" };
hired.push(stolen);
export function steal(kind, color) {
  const base = [...models, ...hired].find((m) => m.id === (STREET[kind] ?? "taxi"));
  for (const key of Object.keys(stolen)) delete stolen[key];
  Object.assign(stolen, base, {
    id: "stolen",
    name: "Stolen " + { suv: "SUV", sedan: "saloon", hatch: "hatchback", van: "van" }[kind],
    kind: "Taken off the street",
    price: 0,
    top: Math.min(base.top, 132),
    colors: [["Original paint", color]],
    spec: streetShapes[kind] ?? base.spec,
    look: LOOKS[kind] ?? { ...base.look, sign: null, band: undefined },
  });
  return stolen.id;
}
export const modelOf = (id) => (id === patrolcar.id ? patrolcar : models.find((m) => m.id === id) ?? hired.find((m) => m.id === id) ?? models[1]);

// What the player owns and drives, kept in the same save as the money.
export function garage(ledger, duty = false, chase = false) {
  const { state } = ledger;
  // City Chase hands you every car in the showroom, and starts you in the
  // Legend R1: a petrol engine you can hear, and nothing quicker but the Apex.
  if (chase) {
    const first = !state.chaseCars;
    state.cars = models.map((m) => m.id);
    if (first || !state.cars.includes(state.drives)) state.drives = "legend";
    state.paints ??= {};
    state.chaseCars = true;
    ledger.save();
  }
  // An officer drives what the station hands out.
  if (duty) {
    state.cars = [patrolcar.id];
    state.drives = patrolcar.id;
    state.paints = {};
  }
  // Everybody gets the new one for nothing, old saves included.
  const gift = !Array.isArray(state.cars);
  if (gift) {
    state.cars = models.filter((m) => !m.price).map((m) => m.id);
    state.drives = "vantor";
    state.paints = {};
    ledger.save();
  }
  // A stolen car is remembered across a reload, or forgotten if the save
  // lost track of it.
  if (state.drives === "stolen") {
    if (state.stolen) steal(state.stolen.kind, state.stolen.color);
    else state.drives = state.cars[0];
  }
  return {
    gift,
    // Whatever was just taken off the street becomes the car you drive. Your
    // own cars wait in the garage.
    steal(kind, color) {
      state.drives = steal(kind, color);
      state.stolen = { kind, color };
      ledger.save();
    },
    get owned() {
      return state.cars;
    },
    get current() {
      return modelOf(state.drives);
    },
    owns: (id) => state.cars.includes(id),
    paint(id = state.drives) {
      const { colors } = modelOf(id);
      return colors[(state.paints[id] ?? 0) % colors.length];
    },
    color(id, index) {
      state.paints[id] = index % modelOf(id).colors.length;
      ledger.save();
    },
    // Buying pays at once. Nothing happens when there is too little money.
    buy(id) {
      const m = modelOf(id);
      if (state.cars.includes(id) || !ledger.pay(m.name, m.price)) return false;
      state.cars.push(id);
      state.drives = id;
      ledger.save();
      return true;
    },
    take(id) {
      if (!state.cars.includes(id)) return false;
      state.drives = id;
      ledger.save();
      return true;
    },
  };
}
