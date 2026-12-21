import { region, world } from "./world.js";
import { anthropic } from "./mode.js";
// Who everybody is and what they wear. `pedestrian(scene, name)` looks names up
// here. Faces, hair and clothes are named after the parts in tools/sculpt.
const gold = 0xd9a94a;
const trainers = (color, sole = 0xe9e7e0, third = 0xb9bcc0) => ["shoe", { color, second: sole, third, rough: 0.75 }],
  leather = (color = 0x17130f) => ["shoe", { color, second: 0x0c0b0a, third: color, rough: 0.5 }],
  boots = ["boot", { color: 0x0e0f11, second: 0x0a0a0b, rough: 0.7 }],
  jeans = (color = 0x24385a) => ["jeans", { color, rough: 0.92 }],
  slacks = (color) => ["slacks", { color }],
  work = (color, pattern = 0) => ["cargo", { color, pattern }],
  suit = (color, tie, pinned = 0) => ["suit", { color, second: tie ?? 0xffffff, third: tie === undefined ? 0xffffff : 0, pattern: pinned }];

// ---- People in the street, in cars and in court -----------------------------
const drivers = [
  { face: "reyes", hair: "crop", beard: true, skin: 0xd9a27c, hairColour: 0x2a1a12, iris: 0x4f6b74, top: ["shirt", { color: 0x8c3a34, second: 0x1e2430, pattern: 2 }], legs: jeans(0x2b3a52), shoes: trainers(0x3a3f48) },
  { face: "omar", hair: "curls", skin: 0x7c4f34, hairColour: 0x0f0d0d, iris: 0x2a1509, top: ["tee", { color: 0x3d6a74, second: 0xe8e2d2, pattern: 3 }], legs: ["slacks", { color: 0x4a4238 }], shoes: trainers(0xe4e2dc, 0xf2f0ea, 0x2f6f86) },
  { face: "grace", woman: true, hair: "bob", skin: 0xeabf9e, hairColour: 0x80552f, iris: 0x4d6b46, top: ["shirt", { color: 0xc8b892, second: 0x8d7a52, pattern: 1 }], legs: jeans(0x27395a), shoes: leather(0x5a3a22) },
  { face: "omar", hair: "buzz", beard: true, skin: 0x5f3b27, hairColour: 0x0c0a0a, iris: 0x241207, top: ["jacket", { color: 0x566b3c, second: 0x2a331f }], legs: jeans(0x1d2430), shoes: trainers(0x17181b, 0xdedbd2) },
  { face: "frank", hair: "thin", skin: 0xf0c9a8, hairColour: 0xa8a39a, iris: 0x55758c, top: ["shirt", { color: 0x8fa3bf, second: 0x3f4a63, pattern: 1 }], legs: ["slacks", { color: 0x57503f }], shoes: leather(0x3a281a) },
  { face: "maya", woman: true, hair: "long", skin: 0xc98f68, hairColour: 0x17110e, iris: 0x3a2010, top: ["tee", { color: 0xb08a3e, second: 0xf0e6cf, pattern: 1 }], legs: jeans(0x1f2c46), shoes: trainers(0xe9e6df, 0xf4f2ec, 0xb5646a) },
];
const coats = [0xca5321, 0x23262c, 0x2f5f8f, 0x2f6b48, 0xd9cdb4, 0xa32a2a];
const robe = (color, more) => ["robe", { color, ...more }],
  black = leather(0x101012);

// Whoever happens to walk by. They come in a limited number of builds, because
// crowd.js draws everybody in the distance with one batch for each. A build is
// a face, a haircut and a cut of clothes; colours, trousers, shoes, height and
// what they carry are different for everybody who shares one.
const builds = {
  tom: { face: "reyes", hair: "crop", top: "jacket" },
  leo: { face: "leo", hair: "fade", top: "hoodie" },
  sami: { face: "leo", hair: "waves", top: "overcoat" },
  kofi: { face: "omar", hair: "buzz", top: "tee" },
  jay: { face: "omar", hair: "curls", top: "shirt" },
  idris: { face: "idris", hair: "afro", top: "hoodie" },
  marcus: { face: "idris", hair: "fade", top: "puffer" },
  dan: { face: "reyes", hair: "beanie", top: "puffer" },
  frank: { face: "frank", hair: "thin", top: "overcoat" },
  imran: { face: "ravi", hair: "side", top: "kurta" },
  dev: { face: "ravi", hair: "crop", top: "shirt" },
  grace: { face: "grace", hair: "bob", top: "shirt" },
  amara: { face: "grace", hair: "afro", top: "jacket" },
  maya: { face: "maya", hair: "long", top: "tee" },
  ella: { face: "maya", hair: "pony", top: "hoodie" },
  noor: { face: "noor", hair: "long", top: "kurta" },
  sana: { face: "noor", hair: "hijab", top: "overcoat" },
  aisha: { face: "maya", hair: "hijab", top: "kurta" },
  mei: { face: "mei", hair: "fringe", top: "overcoat" },
  yuki: { face: "mei", hair: "bob", top: "puffer" },
  nadia: { face: "noor", hair: "pony", top: "jacket" },
};
const women = ["maya", "grace", "noor", "mei"];
const pale = [0xe9e6df, 0xf4f2ec, 0x9aa3ab],
  dark = [0x1b1c20, 0xdedbd2, 0x4a4d54],
  tan = [0x8a6a48, 0xe6dfd0, 0x5c4630],
  bright = [0xd8dde2, 0xffffff, 0xc4472f],
  brown = 0x3b2517;
const passer = (name, look, skin, hairColour, iris, legs, shoes, more = {}) => {
  const { face, hair, top } = builds[name];
  return {
    face,
    hair,
    woman: women.includes(face),
    top: [top, look],
    skin,
    hairColour,
    iris,
    legs: typeof legs === "number" ? jeans(legs) : legs,
    shoes: typeof shoes === "number" ? leather(shoes) : trainers(...shoes),
    ...more,
  };
};
const everyone = [
  passer("tom", { color: 0x2c4a63, second: 0x15202c }, 0xdcaa85, 0x2e1c12, 0x4f6b74, 0x23262d, pale, { carry: "cup" }),
  passer("tom", { color: 0x6d6a4c, second: 0x2c2a1e }, 0xf0c9a8, 0x7a5430, 0x55758c, 0x1f2c46, tan, { glasses: 0x2a1d14, tall: 1.03 }),
  passer("tom", { color: 0x7b2d26, second: 0x1d1416 }, 0xb07a52, 0x120d0b, 0x33200f, 0x3a3d45, pale),
  passer("leo", { color: 0x8b8f96, second: 0xe9e6df, pattern: 1 }, 0xe8bd9c, 0x6a4326, 0x55758c, 0x23262d, pale, { headphones: 0x17181b }),
  passer("leo", { color: 0x2f4d3f, second: 0xd9d2bd }, 0xd2a07a, 0x2e1c12, 0x46301a, 0x35507c, dark, { pack: { color: 0x2b2f38, second: 0x1a1c22, third: 0x8f9499 } }),
  passer("leo", { color: 0xc9a227, second: 0x24262b, pattern: 2 }, 0xf0c9a8, 0xa07c4a, 0x55758c, 0x1d2430, bright, { tall: 0.97 }),
  passer("sami", { color: 0x9b8262, second: 0x22252c }, 0xc48f68, 0x17110d, 0x3a2412, slacks(0x23262d), 0x2a1a10, { glasses: 0x101113, carry: "phone" }),
  passer("sami", { color: 0x2a2e36, second: 0xb9b2a4 }, 0xe8c1a0, 0x4a2f1b, 0x4b6f78, slacks(0x33363d), 0x141210, { carry: "bag", bag: 0x3a2617, tall: 1.02 }),
  passer("kofi", { color: 0xe4dfd2, second: 0x2a2d35, pattern: 3 }, 0x7c4f34, 0x0f0d0d, 0x2a1509, 0x2b3a52, dark, { beard: true, tall: 1.03 }),
  passer("kofi", { color: 0x2d4f4a, second: 0xe8e2d2 }, 0x5f3b27, 0x0c0a0a, 0x241207, 0x1d2430, pale, { headphones: 0xe6e3dc }),
  passer("jay", { color: 0x8c9db4, second: 0x3f4a63, pattern: 1 }, 0x8f5d3d, 0x120d0b, 0x2c170a, 0x2a2f3a, dark),
  passer("jay", { color: 0x7d2f2b, second: 0x1e2430, pattern: 2 }, 0x6b432c, 0x0d0a09, 0x2a160a, 0x26395a, pale, { glasses: 0xb08a4a }),
  passer("idris", { color: 0x5a3a63, second: 0xe9e2d0, pattern: 1 }, 0x6b432c, 0x0d0a09, 0x2a160a, 0x1f2c46, bright),
  passer("idris", { color: 0xd8d2c4, second: 0x2c4a63 }, 0x8a5a3c, 0x14100e, 0x2e190c, 0x26395a, tan, { headphones: 0xa33a2a, tall: 1.02 }),
  passer("marcus", { color: 0x1d3a5f, second: 0xd26a2a, pattern: 1 }, 0x5f3b27, 0x0c0a0a, 0x241207, 0x1d2430, pale, { tall: 1.04 }),
  passer("marcus", { color: 0x25282e, second: 0x17191d }, 0x80523a, 0x100c0a, 0x2a160a, 0x3a3d45, dark, { carry: "phone" }),
  passer("dan", { color: 0x9a3b26, second: 0x2b1c18 }, 0xdcaa85, 0x2f4a4a, 0x4f6b74, 0x2b3a52, tan, { browColour: 0x4a2f1b, beard: true, beardColour: 0x4a2f1b, carry: "cup" }),
  passer("dan", { color: 0x55613f, second: 0x20241a }, 0xeab898, 0xb08a3e, 0x55758c, 0x23262d, dark, { browColour: 0x2e1c12 }),
  passer("frank", { color: 0x4a4c50, second: 0x1c2333, pattern: 1 }, 0xe2b394, 0x9a958c, 0x4b6a7c, slacks(0x2e3138), 0x1a1410, { glasses: 0x6b5a3a, carry: "bag", bag: 0x23262c }),
  passer("frank", { color: 0x35312a, second: 0x7a2f2a }, 0xb07a52, 0x4c4742, 0x33200f, slacks(0x3c3a36), 0x2a1a10, { beard: true }),
  passer("imran", { color: 0xe2ddcf }, 0xb57f5a, 0x1b120d, 0x351d0e, slacks(0xd9d3c2), brown, { beard: true }),
  passer("imran", { color: 0x3a4f5c }, 0xa8734c, 0x14100d, 0x33200f, slacks(0x33464f), brown, { glasses: 0x1a1614 }),
  passer("dev", { color: 0xd9d4c6 }, 0xb57f5a, 0x1b120d, 0x351d0e, 0x4b4436, tan, { pack: { color: 0x5a4a34, second: 0x3a2f22, third: 0xc9b48a } }),
  passer("dev", { color: 0x2f5a58, second: 0x173231, pattern: 1 }, 0x9a6a48, 0x14100e, 0x2e190c, 0x23262d, dark, { glasses: 0x101113 }),
  passer("grace", { color: 0xd8c3b4, second: 0xa56f5c, pattern: 1 }, 0xeabf9e, 0x80552f, 0x4d6b46, 0x27395a, tan, { carry: "bag", bag: 0xb9853f }),
  passer("grace", { color: 0x3c5a4a, second: 0x1a2a22, pattern: 2 }, 0xd9a580, 0x2c1a10, 0x46301a, 0x1c1f27, dark, { glasses: 0x3a2115 }),
  passer("amara", { color: 0xc78a2c, second: 0x2a2018 }, 0x7a4d35, 0x100c0a, 0x2a160a, 0x26395a, pale, { earrings: true }),
  passer("amara", { color: 0x2e4d57, second: 0x15252b }, 0x5f3b27, 0x0c0a0a, 0x241207, 0x1c1f27, bright, { headphones: 0xe6e3dc }),
  passer("maya", { color: 0xb08a3e, second: 0xf0e6cf, pattern: 1 }, 0xc98f68, 0x17110e, 0x3a2010, 0x1f2c46, pale, { earrings: true }),
  passer("maya", { color: 0x6b4a6e, second: 0xe8e2d2 }, 0xe6bb9b, 0x5a2f1b, 0x4d7a86, 0x23262d, dark, { carry: "phone" }),
  passer("maya", { color: 0xdedad0, second: 0x2b4566, pattern: 1 }, 0xf0c9a8, 0xa07c4a, 0x55758c, 0x35507c, pale, { glasses: 0xb08a4a, carry: "bag", bag: 0xe0d8c6 }),
  passer("ella", { color: 0xc77f86, second: 0xf2e9e2 }, 0xf0c9a8, 0xa07c4a, 0x55758c, 0x2b3a52, pale, { headphones: 0xf0ede6 }),
  passer("ella", { color: 0x31406b, second: 0xe9e2d0, pattern: 1 }, 0xe0b08e, 0x5b3520, 0x4b6f78, 0x1d2638, bright, { pack: { color: 0x7a3b45, second: 0x4a222a, third: 0xe0c9a0 } }),
  passer("noor", { color: 0x7b2f45 }, 0xc48f68, 0x17110d, 0x3a2412, slacks(0xe2d8c6), brown, { earrings: true, carry: "bag", bag: 0x8a5a34 }),
  passer("noor", { color: 0x2f6e6a }, 0xb57f5a, 0x120d0b, 0x351d0e, slacks(0xd9cfba), brown, { earrings: true }),
  passer("sana", { color: 0x8a7a68, second: 0x2a2620 }, 0xd9a580, 0x4a5f7a, 0x46301a, slacks(0x2a2d35), 0x2a1a10, { browColour: 0x1b120d, carry: "bag", bag: 0x2b1d14 }),
  passer("sana", { color: 0x23303f, second: 0xb7ab98 }, 0xc98f68, 0xd3c4b2, 0x3a2412, slacks(0x1c1f27), pale, { browColour: 0x17110d, glasses: 0x1a1614 }),
  passer("aisha", { color: 0xa9672f }, 0xb57f5a, 0x7a2f3a, 0x351d0e, slacks(0x4a2f22), brown, { browColour: 0x120d0b }),
  passer("aisha", { color: 0x4c5f49 }, 0x9a6a48, 0xc9b48f, 0x2e190c, slacks(0xcfc6b2), brown, { browColour: 0x120d0b, carry: "phone" }),
  passer("mei", { color: 0xb8a68a, second: 0x2b2f3a }, 0xeac5a4, 0x14100e, 0x2e190c, slacks(0x23262d), 0x1a1410, { carry: "cup" }),
  passer("mei", { color: 0x7a2f35, second: 0xe2dccb }, 0xe0b08e, 0x2c1a10, 0x33200f, 0x1c1f27, dark, { glasses: 0x101113 }),
  passer("yuki", { color: 0xd9d3c4, second: 0x9a8f78 }, 0xeac5a4, 0x2c1a10, 0x2e190c, 0x26395a, pale),
  passer("yuki", { color: 0x5f7f97, second: 0x23303b, pattern: 1 }, 0xe6bb9b, 0x14100e, 0x33200f, 0x23262d, bright, { carry: "cup" }),
  passer("nadia", { color: 0x8a3f4e, second: 0x24161b }, 0xc98f68, 0x1b120d, 0x3a2412, 0x23262d, pale, { earrings: true }),
  passer("nadia", { color: 0x2f3338, second: 0x17191d }, 0xe0b08e, 0x5b3520, 0x4b6f78, 0x1d2638, tan, { carry: "phone" }),
];
// Kurtas and headscarves are everywhere in Lahore and Mumbai, and puffers and
// wool coats in London and New York.
const local = { pk: ["imran", "imran", "noor", "sana", "aisha"], in: ["imran", "noor", "noor", "aisha", "dev"], uk: ["sami", "yuki", "dan"], us: ["idris", "marcus", "mei"] }[region] ?? [];
const warm = region === "pk" || region === "in";
const same = (who, name) => who.face === builds[name].face && who.hair === builds[name].hair && who.top[0] === builds[name].top;
export const passers = everyone.filter((who) => !warm || !["puffer", "overcoat"].includes(who.top[0]) || same(who, "sana"));
for (const name of local) passers.push(...everyone.filter((who) => same(who, name)));
// Anthropic mode: faces removed for safety. Up close everybody on the pavement
// has a smooth mannequin head with nothing on it (people.js). Further off the
// crowd keeps its usual builds, all in mannequin cream, which reads the same.
export const MASK = 0xe2d7c4;
const faceless = (who) => ({ ...who, hairColour: MASK, browColour: MASK, skin: 0xd8ccb9, beard: false, glasses: 0, headphones: 0, earrings: false, blank: true });
if (anthropic) passers.forEach((who, i) => (passers[i] = faceless(who)));

// ---- Uniforms ----------------------------------------------------------------
const force = {
  uk: { shirt: 0x171a21, legs: 0x12141a, vest: { color: world.police, second: 0x10203f, pattern: 1 }, hat: ["peaked", { color: 0x10131b, second: 0x10131b, third: 0xc9ced6, pattern: 1 }], crest: 0xc9ced6 },
  us: { shirt: 0x1a2742, legs: 0x141d33, vest: { color: 0x10141d, second: 0x10141d }, hat: ["corners", { color: 0x141d34, second: 0x0f1628, third: gold }], crest: gold },
  pk: { shirt: 0x3d4a37, legs: 0x38432f, vest: { color: 0x14171a, second: 0x14171a }, hat: ["peaked", { color: 0x2f3a2c, second: 0x7d1d22, third: gold }], crest: gold },
  in: { shirt: 0xa98b5a, legs: 0x9b7f50, vest: { color: 0x1a1c20, second: 0x1a1c20 }, hat: ["peaked", { color: 0x9b7f50, second: 0x2d2017, third: gold }], crest: gold },
}[region];
const officers = [
  { face: "reyes", hair: "under", skin: 0xc8906a, hairColour: 0x1a120d, iris: 0x3c2413 },
  { face: "grace", woman: true, hair: "underBun", skin: 0xd9a580, hairColour: 0x2c1a10, iris: 0x46301a },
  { face: "omar", hair: "under", skin: 0x6b432c, hairColour: 0x0d0a09, iris: 0x2a160a },
  { face: "frank", hair: "under", skin: 0xe2b394, hairColour: 0x57432f, iris: 0x4b6a7c },
  { face: "maya", woman: true, hair: "underBun", skin: 0xb57f5a, hairColour: 0x120d0b, iris: 0x351d0e },
  { face: "ravi", hair: "under", beard: true, skin: 0xa8734c, hairColour: 0x14100d, iris: 0x33200f },
];
const uniform = (who) => ({
  ...who,
  hat: force.hat,
  top: ["polo", { color: force.shirt, second: 0x0c0d10, third: force.crest }],
  legs: work(force.legs),
  shoes: boots,
  vest: force.vest,
  belt: { color: 0x0c0c0e, rough: 0.75 },
  radio: true,
});
// Paramedics wear what they wear where the player is.
const scrubs = { uk: 0x17452e, us: 0x1b2a47, pk: 0x8a2327, in: 0x24507c }[region];
const medic = (who) => ({
  ...who,
  top: ["coat", { color: { uk: 0xdfe62a, us: 0xc6f135, pk: 0xe9862a, in: 0xe4e42e }[region], second: scrubs, word: 1 }],
  legs: work(scrubs, 4),
  shoes: boots,
  gloves: { color: 0x2c62c4, rough: 0.8 },
  radio: true,
  stethoscope: true,
});

// The player's jacket. Every room draws its own copy of the player, so they all
// point at this colour and the wardrobe changes all of them at once.
const you = { face: "ravi", skin: 0xb88462, hairColour: 0x17100c, iris: 0x3f2613 };
export const wardrobe = {
  "": { ...you, hair: "under", hat: ["cap", { color: 0x25344b, second: 0xe8e2d4 }], top: ["jacket", { color: "yours", second: 0x1b1d22 }], legs: jeans(0x26395a), shoes: trainers(0xeceae4, 0xf4f2ee, 0x9aa3ab), pack: { color: 0x3c5154, second: 0x24302f, third: 0xd98a3c } },
  criminal: { ...you, hair: "balaclava", hairColour: 0x15161a, top: ["jacket", { color: 0x17181c, second: 0x101114 }], hood: { color: 0x131418 }, legs: work(0x121317), shoes: boots, gloves: { color: 0x101113, rough: 0.9 }, pack: { color: 0x1a1c21, second: 0x121317, third: 0x2a2d33 } },
  anthropic: faceless({ ...you, top: ["tee", { color: 0xc8643c, second: 0xf2e6d6, pattern: 1 }], legs: jeans(0x26395a), shoes: trainers(0xeceae4, 0xf4f2ee, 0x9aa3ab) }),
  inmate: { ...you, hair: "crop", top: ["shirt", { color: 0xd9661a, word: 2 }], legs: slacks(0xcf5f16), shoes: trainers(0xdedad0, 0xe9e6df, 0xcac6bc) },
  police: officers.map(uniform),
  // The player, on duty.
  officer: uniform({ ...you, hair: "under" }),
  medic: [
    medic({ face: "grace", woman: true, hair: "bun", skin: 0xe0b08e, hairColour: 0x5b3520, iris: 0x4b6f78 }),
    medic({ face: "omar", hair: "buzz", beard: true, skin: 0x80523a, hairColour: 0x100c0a, iris: 0x2a160a }),
  ],
  clerk: { face: "reyes", hair: "side", skin: 0xd2a07a, hairColour: 0x3a2416, iris: 0x3a5a52, top: ["shirt", { color: 0xe4e1da }], legs: ["slacks", { color: 0x1c1e23 }], shoes: black, apron: { color: 0x1a2226, third: 0xe0a24a } },
  ...Object.fromEntries(drivers.map((d, i) => ["driver" + i, d])),
  ...Object.fromEntries(coats.map((color, i) => ["passenger" + i, { ...drivers[(i + 4) % 6], top: i % 2 ? ["jacket", { color, second: 0x1c1e22 }] : ["shirt", { color }] }])),
  // Courts with wigs, and one without.
  judge: { face: "frank", hair: "wig", skin: 0xe0b596, hairColour: 0xd8d2c2, iris: 0x4a6478, top: robe(0x7c1622, { second: 0x9a2a2e, pattern: 1 }), legs: slacks(0x17181c), shoes: black },
  justice: { face: "frank", hair: "thin", skin: 0xc98f68, hairColour: 0x8d8a84, iris: 0x3a2412, top: robe(0x15161a), legs: slacks(0x17181c), shoes: black },
  prosecutor: { face: "reyes", hair: "wig", skin: 0xd8a582, hairColour: 0xd8d2c2, iris: 0x4a3a26, top: robe(0x14151a), legs: slacks(0x14151a), shoes: black },
  defender: { face: "omar", hair: "wig", skin: 0x8f5d3d, hairColour: 0xd8d2c2, iris: 0x2c170a, top: robe(0x14151a), legs: slacks(0x14151a), shoes: black },
  counsel0: { face: "reyes", hair: "side", skin: 0xd8a582, hairColour: 0x3b2619, iris: 0x47606a, top: suit(0x23324d, 0x8c1f2c, 1), legs: slacks(0x1c2940), shoes: black },
  counsel1: { face: "omar", hair: "buzz", skin: 0x8f5d3d, hairColour: 0x120d0b, iris: 0x2c170a, top: suit(0x33363d, 0x2b5c8a, 1), legs: slacks(0x2a2c32), shoes: black },
  usher: { face: "frank", hair: "thin", skin: 0xc98f68, hairColour: 0x6b655c, iris: 0x3a2412, top: suit(0x1d2026, 0x3a3f49), legs: slacks(0x1d2026), shoes: black },
  // The news desk.
  anchor0: { face: "ravi", hair: "side", skin: 0xb9805a, hairColour: 0x17110e, iris: 0x3a2412, top: suit(0x1d2b4a, 0xb3202c, 1), legs: slacks(0x182238), shoes: black },
  anchor1: { face: "maya", woman: true, hair: "long", skin: 0xe6bb9b, hairColour: 0x5a2f1b, iris: 0x4d7a86, top: suit(0x7a1f35), legs: slacks(0x232830), shoes: black },
  reporter: { face: "grace", woman: true, hair: "bob", skin: 0x8a5a3c, hairColour: 0x14100e, iris: 0x2e190c, top: suit(0xb08a4c), legs: slacks(0x2a2d35), shoes: black },
  crew: { face: "reyes", hair: "under", beard: true, skin: 0xd9a27c, hairColour: 0x2a1a12, iris: 0x4a3018, hat: ["cap", { color: 0x1c1f25, second: 0x8f1f2a }], top: ["tee", { color: 0x22262d }], legs: jeans(0x1c2230), shoes: trainers(0x1c1e22), headset: true },
  // The other life.
  brother: { ...you, hair: "crop", beard: true, hairColour: 0x15100d, top: ["shirt", { color: 0x2f3b33, second: 0x18201b, pattern: 2 }], legs: jeans(0x1d2638), shoes: trainers(0x1b1c20), chain: true },
  smuggler: { face: "frank", hair: "under", beard: true, skin: 0xc08a66, hairColour: 0x4a4038, iris: 0x50626a, hat: ["cap", { color: 0x3a3428, second: 0x8a7a55 }], top: ["jacket", { color: 0x4a3524, second: 0x241a12 }], legs: work(0x2c2f33), shoes: boots, headset: true },
  cabbie: { face: "frank", hair: "thin", beard: true, skin: 0xa36b47, hairColour: 0x3a332e, beardColour: 0x6d665e, iris: 0x301a0c, top: ["kurta", { color: 0xd8d2c0 }], legs: ["slacks", { color: 0xcfc8b4 }], shoes: leather(0x3c2616) },
};
