// What everybody else wears: skin, hair, top and trousers, plus anything on
// top of that. `pedestrian(scene, name)` looks names up here.
const juror = [
  [0xd9a27c, 0x2a1a12, 0x8c3a34, 0x2b313b],
  [0x7c4f34, 0x0f0d0d, 0x3d6a74, 0x4a4238],
  [0xeabf9e, 0x80552f, 0xc8b892, 0x27395a],
  [0x5f3b27, 0x0c0a0a, 0x566b3c, 0x2b2b31],
  [0xf0c9a8, 0xa8a39a, 0x3f4a63, 0x3c3a37],
  [0xc98f68, 0x17110e, 0xb08a3e, 0x22262e],
];
export const wardrobe = {
  ...Object.fromEntries(juror.map((look, i) => ["driver" + i, { look }])),
  // Courts with wigs, and one without.
  judge: { look: [0xe0b596, 0xe9e5da, 0x7c1622, 0x17181c], robe: 0x7c1622, sash: 0xd9c9a3, wig: true, bands: true },
  justice: { look: [0xc98f68, 0x8d8a84, 0x15161a, 0x17181c], robe: 0x15161a, bands: true },
  prosecutor: { look: [0xd8a582, 0xe9e5da, 0x14151a, 0x14151a], robe: 0x14151a, bands: true, wig: true },
  defender: { look: [0x8f5d3d, 0xe9e5da, 0x14151a, 0x14151a], robe: 0x14151a, bands: true, wig: true },
  counsel0: { look: [0xd8a582, 0x3b2619, 0x23324d, 0x1c2940], suit: 0x8c1f2c },
  counsel1: { look: [0x8f5d3d, 0x120d0b, 0x33363d, 0x2a2c32], suit: 0x2b5c8a },
  usher: { look: [0xc98f68, 0x211813, 0x1d2026, 0x1d2026], suit: 0x3a3f49 },
  // The news desk.
  anchor0: { look: [0xb9805a, 0x17110e, 0x1d2b4a, 0x182238], suit: 0xb3202c },
  anchor1: { look: [0xe6bb9b, 0x5a2f1b, 0x7a1f35, 0x232830], suit: 0xf0ece4, long: true },
  reporter: { look: [0x7c4f34, 0x0f0d0d, 0xc6a15a, 0x2a2d35], suit: 0x2a2d35 },
  crew: { look: [0xd9a27c, 0x2a1a12, 0x22262d, 0x2b313b], headset: true },
  // The other life.
  criminal: { look: [0x0d0e11, 0x0d0e11, 0x121317, 0x0e0f12], mask: true },
  brother: { look: [0xb37651, 0x15100d, 0x2a2420, 0x1d222c], beard: true, chain: true },
  smuggler: { look: [0xc08a66, 0x2b2622, 0x3d3226, 0x2c2f33], beard: true, headset: true },
  cabbie: { look: [0xa36b47, 0x1a1411, 0xd8d2c0, 0xcfc8b4], beard: true, long: false, kurta: 0xd8d2c0 },
};
