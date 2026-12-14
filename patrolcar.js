import * as T from "three";
import { box, greenhouse, liners, lower, merge, wheel } from "./bodywork.js";
import { fittings, interceptor, policePaint } from "./interceptor.js";
import { region } from "./world.js";

// The police car the player drives: the same estate as the ones in traffic,
// with everything rig.js gives the other cars, plus a light bar.
export const patrolcar = {
  id: "patrol", name: "Interceptor", kind: "Response car", duty: true,
  top: 186, go: 1.6, grip: 1.36, stop: 1.5, soft: 0.32, eye: 0.17, sound: { pitch: 0.92 },
  about: "Blue lights, big engine, reinforced nose.",
  colors: [["Fleet white", 0xffffff]],
  spec: interceptor,
};
export function cruiser() {
  const spec = interceptor,
    root = new T.Group(),
    cabin = greenhouse(spec, 2),
    kit = fittings();
  const paint = policePaint(new T.MeshPhysicalMaterial({ clearcoat: 1, clearcoatRoughness: 0.06, metalness: 0.2, roughness: 0.3, color: 0xffffff, side: T.DoubleSide })),
    glass = new T.MeshPhysicalMaterial({ clearcoat: 1, clearcoatRoughness: 0.04, color: 0x05070b, roughness: 0.08, metalness: 0.4, side: T.DoubleSide }),
    rubber = new T.MeshStandardMaterial({ color: 0x17191a, roughness: 0.91, side: T.DoubleSide }),
    dark = new T.MeshStandardMaterial({ color: 0x101216, roughness: 0.6, metalness: 0.2, side: T.DoubleSide }),
    alloy = new T.MeshStandardMaterial({ color: 0xb9bec4, metalness: 0.85, roughness: 0.28 }),
    light = new T.MeshBasicMaterial({ color: 0xff283b });
  const add = (geometry, material) => {
    const mesh = new T.Mesh(geometry, material);
    root.add(mesh);
    return mesh;
  };
  add(lower(spec, 2), paint);
  add(cabin.panels, paint);
  add(cabin.glass, glass);
  add(merge(liners(spec, spec.w - 0.26)), rubber);
  add(
    merge([
      ...kit.dark,
      ...[-1, 1].map((s) => box(0.2, 0.12, 0.09, s * (spec.w + 0.06), spec.mirror, spec.cabin[0][0] + 0.52)),
    ]),
    dark,
  );
  add(kit.chrome, alloy);
  const beams = [-1, 1].map((s) => {
    const lit = new T.MeshBasicMaterial({ color: new T.Color(2.6, 2.5, 2.3) });
    add(box(0.34, 0.075, 0.1, s * (spec.w - 0.31), spec.nose - 0.04, spec.front - 0.04), lit);
    add(merge([box(0.354, 0.022, 0.016, s * 0.614, 0.724, -2.396), box(0.022, 0.096, 0.016, s * 0.778, 0.687, -2.396)]), lit);
    return lit;
  });
  add(
    merge(
      [-1, 1].flatMap((s) => [
        box(0.36, 0.095, 0.04, s * (spec.w - 0.25), spec.tail - 0.02, spec.back + 0.045),
        box(0.4, 0.024, 0.014, s * 0.617, 0.926, 2.369),
        box(0.028, 0.13, 0.014, s * 0.796, 0.86, 2.369),
        box(0.301, 0.021, 0.012, s * 0.153, 1.571, 1.876),
      ]),
    ),
    light,
  );
  // Four lenses on either side of the roof, two in the grille, two at the back.
  const flashers = [-1, 1].map((s) => {
    const lens = new T.MeshBasicMaterial(),
      white = new T.MeshBasicMaterial();
    add(merge([1, 2, 3].map((j) => box(0.15, 0.084, 0.303, s * (0.09 + 0.159 * j), 1.742, 0.135))), lens);
    add(box(0.15, 0.084, 0.303, s * 0.09, 1.742, 0.135), white);
    add(merge([box(0.144, 0.054, 0.023, s * 0.298, 0.569, -2.414), box(0.186, 0.046, 0.032, s * 0.52, 1.144, 2.111)]), lens);
    return { s, lens, white, tone: new T.Color(s === 1 && region !== "uk" ? 0xff1028 : 0x155aff) };
  });
  const parts = wheel(0.33, 0.233, 12),
    wheels = [];
  for (const s of [-1, 1])
    for (const z of spec.arches) {
      const assembly = new T.Group();
      assembly.position.set(s * (spec.w - 0.13), 0.33, z);
      for (const [g, m] of [[parts.tire, rubber], [parts.rim, alloy], [parts.disc, dark]]) assembly.add(new T.Mesh(g, m));
      root.add(assembly);
      wheels.push(assembly);
    }
  return {
    root, paint, light, beams, wheels, radius: 0.33,
    top: Math.max(...spec.rows.map((row) => Math.max(row[2], row[3]))) + 0.06,
    tail: [spec.w - 0.25, spec.tail, spec.back + 0.07],
    jets: [],
    signals: [[spec.w - 0.17, 0.58, spec.front - 0.03], [spec.w - 0.17, 0.58, spec.back + 0.03]],
    // Two quick flashes on one side, then two on the other.
    beacons(on, time) {
      for (const { s, lens, white, tone } of flashers) {
        const pulse = (time * 2.15 + (s > 0 ? 0.5 : 0)) % 1,
          lit = on && (pulse < 0.128 || (pulse > 0.208 && pulse < 0.336));
        lens.color.copy(tone).multiplyScalar(lit ? 14 : 0.49);
        white.color.setHex(0xd3eeff).multiplyScalar(lit ? 14 : 0.49);
      }
    },
  };
}
