import { wardrobe } from "./wardrobe.js";
import { mode } from "./mode.js";
import { district, road, snap } from "./navigation.js";
import { ARM, BODY, HEAD, HIP, LEG, figure, shoulders } from "./people.js";
import { slipAt, slipHeight } from "./river.js";
import { locomote, THIGH, SHIN, SOLE } from "./locomotion.js";
import { gait } from "./explore.js";
const ease01 = (x) => {
  const t = Math.min(1, Math.max(0, x));
  return t * t * (3 - 2 * t);
};
import * as T from "three";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";

// The player's jacket. Every room draws its own copy of the player, so they
// share this material and the wardrobe changes all of them at once.
export const jackets = [
  ["Orange", 0xca5321],
  ["Black", 0x23262c],
  ["Denim blue", 0x2f5f8f],
  ["Forest green", 0x2f6b48],
  ["Cream", 0xd9cdb4],
  ["Red", 0xa32a2a],
];
const yours = new T.Color(jackets[0][1]);
export const wear = (index) => yours.setHex(jackets[index % jackets.length][1]);
// How many of each kind are in a scene, so that no two officers look the same.
const cast = new WeakMap();
function someone(scene, outfit) {
  const entry = wardrobe[outfit] ?? (outfit.startsWith("passenger") ? wardrobe["passenger" + (Number(outfit.slice(9)) % jackets.length)] : wardrobe[""]);
  if (!Array.isArray(entry)) return entry;
  if (!cast.has(scene)) cast.set(scene, {});
  const seen = cast.get(scene);
  seen[outfit] = (seen[outfit] ?? -1) + 1;
  return entry[seen[outfit] % entry.length];
}

const metal = (color, roughness, metalness) => new T.MeshStandardMaterial({ color, roughness, metalness }),
  steel = metal(0xc9d0d6, 0.28, 0.85),
  gunmetal = metal(0x1b1d21, 0.36, 0.7),
  polymer = metal(0x0f1012, 0.62, 0),
  gauze = metal(0xe9e6de, 0.95, 0),
  gold = metal(0xd9a94a, 0.28, 0.9),
  glass = metal(0x07090c, 0.08, 0.2);

// Shapes that every person carries (the cuffs, the pistol, the phone) are the
// same for everybody, so they are made once and shared.
const kept = new Map();
const keep = (key, make) => {
  let g = kept.get(key);
  if (!g) kept.set(key, (g = make()));
  return g;
};
const roundBox = (w, h, d, r) => keep("box" + [w, h, d, r], () => new RoundedBoxGeometry(w, h, d, 2, r));
const cylinder = (...a) => keep("cyl" + a, () => new T.CylinderGeometry(...a));
const torus = (...a) => keep("torus" + a, () => new T.TorusGeometry(...a));
const sphere = (...a) => keep("ball" + a, () => new T.SphereGeometry(...a));
const blob = new T.PlaneGeometry(1.04, 1.34),
  dusk = new T.ShaderMaterial({
    transparent: true,
    depthWrite: false,
    vertexShader: "varying vec2 st;void main(){st=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
    fragmentShader: "varying vec2 st;void main(){float d=length(st-.5);gl_FragColor=vec4(.015,.02,.035,.46*(1.-smoothstep(.0,.5,d)));}",
  });

// For each pose: how far the palms turn down, then the left and the right hand.
const palms = {
  table: [1.35, "relaxed", "relaxed"],
  seated: [1.25, "relaxed", "relaxed"],
  ride: [1.3, "grip", "grip"],
  surrender: [1.5, "flat", "flat"],
  shut: [1.4, "flat", "flat"],
  cuffed: [1.5, "relaxed", "relaxed"],
  cuffing: [0.5, "grip", "grip"],
  escort: [0.4, "relaxed", "grip"],
  radar: [0.0, "relaxed", "grip"],
  bagging: [0.9, "relaxed", "grip"],
  smash: [0.3, "relaxed", "grip"],
  rant: [1.0, "flat", "flat"],
  film: [0.0, "relaxed", "relaxed"],
  phone: [0.0, "relaxed", "relaxed"],
  waiting: [1.1, "relaxed", "relaxed"],
  lift: [0.9, "relaxed", "relaxed"],
  push: [0.2, "grip", "grip"],
  punch: [0.9, "grip", "grip"],
};

// `outfit` is a name from wardrobe.js, or the clothes themselves. `keen` above 1
// saves detail: the person looks that many times further away than they are. 0 is
// for pictures taken with another camera than the game's: always full detail.
export function pedestrian(scene, outfit = "", { keen = 1 } = {}) {
  const police = outfit === "police",
    // The player is whoever was picked at the start.
    who = outfit.face ? outfit : someone(scene, outfit || { criminal: "criminal", police: "officer", anthropic: "anthropic" }[mode] || ""),
    woman = !!who.woman,
    booted = who.shoes[0] === "boot";
  const root = new T.Group();
  scene.add(root);
  // Women are a little shorter. Their shoulders are narrower as it is.
  root.scale.setScalar((woman ? 0.945 : 1) * (who.tall ?? 1));
  function joint(parent, x, y, z) {
    const obj = new T.Group();
    obj.position.set(x, y, z);
    parent.add(obj);
    return obj;
  }
  function part(parent, shape, mat, x = 0, y = 0, z = 0) {
    const mesh = new T.Mesh(shape, mat);
    parent.add(mesh);
    mesh.position.set(x, y, z);
    mesh.castShadow = mesh.receiveShadow = true;
    return mesh;
  }
  const box = (parent, mat, x, y, z, w, h, d, r = 0.004) => part(parent, roundBox(w, h, d, r), mat, x, y, z);
  const tube = (parent, mat, points, r) => part(parent, keep("tube" + points + r, () => new T.TubeGeometry(new T.CatmullRomCurve3(points.map((p) => new T.Vector3(...p))), 40, r, 8)), mat);
  const hip = joint(root, 0, HIP, 0),
    body = joint(hip, 0, BODY, 0),
    head = joint(body, ...HEAD);
  const limbs = [];
  for (const s of [-1, 1]) {
    const thigh = joint(hip, s * LEG.x, 0, 0),
      shin = joint(thigh, 0, -LEG.thigh, 0),
      foot = joint(shin, 0, -LEG.shin, 0),
      arm = joint(body, s * shoulders(woman), ARM.y, 0),
      forearm = joint(arm, 0, -ARM.upper, 0);
    // The hand turns on the forearm, as wrists do.
    const hand = joint(forearm, 0, 0, 0);
    if (police && s === 1) {
      // The speed gun: a barrel along the hand, a grip in it and a screen.
      const meter = joint(hand, -0.018, -0.335, 0);
      box(meter, polymer, 0, 0, 0.012, 0.026, 0.032, 0.1, 0.008);
      box(meter, polymer, 0, -0.02, -0.074, 0.074, 0.15, 0.07, 0.012);
      const lens = part(meter, cylinder(0.03, 0.033, 0.03, 28), polymer, 0, -0.107, -0.074);
      part(lens, cylinder(0.026, 0.026, 0.004, 28), glass, 0, -0.0155, 0);
      box(meter, metal(0x62d9ae, 0.3, 0), 0, 0.056, -0.074, 0.05, 0.004, 0.034, 0.001);
      hand.userData.meter = meter;
    }
    // Handcuffs, only there when the pose asks for them.
    const cuff = new T.Group();
    for (const y of [-0.238, -0.246]) {
      const loop = new T.Mesh(torus(0.0335, 0.0042, 8, 28), steel);
      loop.rotation.x = Math.PI / 2;
      loop.position.y = y;
      cuff.add(loop);
    }
    if (s > 0)
      for (let j = 1; j < 6; j++) {
        const link = new T.Mesh(torus(0.0085, 0.0022, 6, 14), steel);
        link.position.set(-0.034 - j * 0.0125, -0.242, 0);
        link.rotation.x = j % 2 ? 0 : Math.PI / 2;
        cuff.add(link);
      }
    cuff.visible = false;
    forearm.add(cuff);
    limbs.push({ s, thigh, shin, foot, arm, forearm, hand, cuff });
  }
  const top = who.top[0] === "jacket" ? { ...who, top: ["jacket", { ...who.top[1], ...(who.top[1].color === "yours" && { color: yours }) }] } : who,
    look = figure({ root, hip, body, head, limbs }, top, keen);
  if (who.chain) tube(body, gold, [[-0.075, 0.5, 0.012], [-0.078, 0.47, -0.07], [-0.045, 0.4, -0.132], [0, 0.365, -0.142], [0.045, 0.4, -0.132], [0.078, 0.47, -0.07], [0.075, 0.5, 0.012]], 0.0032);
  if (who.stethoscope) {
    tube(body, polymer, [[-0.04, 0.3, -0.155], [-0.07, 0.4, -0.142], [-0.086, 0.485, -0.07], [-0.06, 0.52, 0.045], [0.06, 0.52, 0.045], [0.086, 0.485, -0.07], [0.075, 0.4, -0.142], [0.05, 0.27, -0.16]], 0.0052);
    part(body, cylinder(0.019, 0.017, 0.011, 24), steel, -0.04, 0.29, -0.158).rotation.x = Math.PI / 2;
  }
  if (who.headset) {
    const band = part(head, torus(0.1, 0.006, 8, 30, Math.PI), polymer, 0, 0.165, 0.004);
    band.scale.y = 1.16;
    for (const s of [-1, 1]) {
      const cup = part(head, cylinder(0.034, 0.03, 0.026, 24), polymer, s * 0.094, 0.138, 0.01);
      cup.rotation.z = (-s * Math.PI) / 2;
    }
    tube(head, polymer, [[-0.1, 0.128, 0.0], [-0.1, 0.095, -0.05], [-0.075, 0.072, -0.1], [-0.035, 0.07, -0.122]], 0.0026);
    part(head, sphere(0.0085, 12, 10), polymer, -0.033, 0.07, -0.123);
  }
  if (who.glasses) {
    // Two rims, a bridge and arms that run back over the ears.
    const frame = metal(who.glasses, 0.35, 0.15);
    for (const s of [-1, 1]) {
      const rim = part(head, torus(0.0205, 0.0017, 8, 32), frame, s * 0.0318, 0.1462, -0.1045);
      rim.scale.y = 0.86;
      rim.rotation.y = -s * 0.16;
      tube(head, frame, [[s * 0.0515, 0.1505, -0.1005], [s * 0.0725, 0.1525, -0.066], [s * 0.0795, 0.1535, -0.02], [s * 0.0805, 0.15, 0.012]], 0.0016);
    }
    tube(head, frame, [[-0.0125, 0.149, -0.1065], [0, 0.1515, -0.109], [0.0125, 0.149, -0.1065]], 0.0016);
  }
  if (who.headphones) {
    const shell = metal(who.headphones, 0.5, 0.05);
    const band = part(head, torus(0.103, 0.0075, 10, 40, Math.PI), shell, 0, 0.158, 0.006);
    band.scale.y = 1.2;
    for (const s of [-1, 1]) {
      part(head, cylinder(0.036, 0.034, 0.02, 28), polymer, s * 0.0915, 0.138, 0.008).rotation.z = (-s * Math.PI) / 2;
      part(head, cylinder(0.03, 0.036, 0.016, 28), shell, s * 0.1075, 0.138, 0.008).rotation.z = (-s * Math.PI) / 2;
    }
  }
  if (who.earrings) for (const s of [-1, 1]) part(head, torus(0.0088, 0.0014, 8, 24), gold, s * 0.0815, 0.1005, 0.006).rotation.y = Math.PI / 2;
  // What somebody has with them: a coffee, a phone they are reading, or a bag.
  const cup = new T.Group(),
    bag = new T.Group();
  if (who.carry === "cup") {
    const paper = metal(0xe8e2d6, 0.8, 0),
      sleeve = metal(0x8a5f3c, 0.9, 0);
    part(cup, cylinder(0.0385, 0.029, 0.108, 24), paper);
    part(cup, cylinder(0.0372, 0.0325, 0.045, 24, 1, true), sleeve, 0, 0.002, 0).scale.set(1.03, 1, 1.03);
    part(cup, cylinder(0.037, 0.041, 0.013, 24), polymer, 0, 0.058, 0);
    root.add(cup);
  }
  if (who.carry === "bag") {
    // Hung from the left hand. It keeps itself upright while the arm swings.
    const hide = metal(who.bag, 0.62, 0);
    box(bag, hide, 0, -0.27, 0, 0.1, 0.23, 0.31, 0.018);
    box(bag, hide, 0, -0.172, 0, 0.104, 0.05, 0.316, 0.014);
    box(bag, gold, 0.052, -0.2, 0, 0.004, 0.016, 0.03, 0.002);
    for (const x of [-0.03, 0.03]) tube(bag, hide, [[x, -0.16, -0.085], [x * 0.7, -0.06, -0.055], [x * 0.25, -0.004, 0], [x * 0.7, -0.06, 0.055], [x, -0.16, 0.085]], 0.0055);
    root.add(bag);
  }
  // A bandage round the head, for those who needed one.
  const bandage = new T.Group();
  if (outfit) {
    const wrap = part(bandage, cylinder(0.0985, 0.096, 0.042, 40, 1, true), gauze, 0, 0.198, 0.002);
    wrap.scale.z = 1.17;
    wrap.rotation.x = 0.1;
    gauze.side = T.DoubleSide;
    box(bandage, gauze, 0.05, 0.204, -0.098, 0.05, 0.046, 0.016, 0.006).rotation.y = -0.5;
  }
  bandage.visible = false;
  head.add(bandage);
  const shade = part(root, blob, dusk, 0, 0.013, 0);
  shade.castShadow = false;
  shade.rotation.x = -Math.PI / 2;
  // A phone in the right hand, for whoever needs one.
  const mobile = new T.Group();
  box(mobile, polymer, 0, 0, 0, 0.0085, 0.15, 0.072, 0.004);
  box(mobile, glass, -0.0042, 0, 0, 0.0016, 0.144, 0.067, 0.0006);
  for (const z of [0.018, 0.0]) part(mobile, cylinder(0.006, 0.006, 0.003, 16), glass, 0.005, 0.056, z).rotation.z = Math.PI / 2;
  mobile.position.set(-0.03, -0.35, -0.012);
  limbs[1].hand.add(mobile);
  mobile.visible = false;
  // A pistol in the fist, along the forearm, so it points wherever the arm does.
  const pistol = new T.Group();
  {
    const grip = box(pistol, polymer, 0, 0.004, 0.012, 0.025, 0.034, 0.094, 0.007); // in the hand
    grip.rotation.x = 0.2;
    box(pistol, polymer, 0, -0.052, -0.036, 0.024, 0.128, 0.02, 0.004); // the frame
    box(pistol, gunmetal, 0, -0.062, -0.058, 0.0255, 0.182, 0.027, 0.004); // the slide
    const barrel = part(pistol, cylinder(0.0068, 0.0068, 0.012, 16), gunmetal, 0, -0.155, -0.056);
    part(barrel, cylinder(0.0045, 0.0045, 0.013, 12), polymer);
    for (const [y, w] of [[-0.145, 0.004], [0.018, 0.012]]) box(pistol, polymer, 0, y, -0.074, w, 0.006, 0.006, 0.001); // the sights
    for (let i = 0; i < 6; i++) box(pistol, polymer, 0, 0.012 - i * 0.005, -0.058, 0.0262, 0.0018, 0.022, 0.0005);
    const guard = part(pistol, torus(0.016, 0.0025, 6, 20), polymer, 0, -0.036, -0.013);
    guard.rotation.y = Math.PI / 2;
    box(pistol, polymer, 0, -0.034, -0.018, 0.005, 0.005, 0.014, 0.001); // the trigger
    pistol.position.set(-0.02, -0.333, 0.0);
    limbs[1].hand.add(pistol);
    pistol.visible = false;
  }
  // Bend an arm so that its hand ends up at a point in the world.
  const down = new T.Vector3(0, -1, 0),
    goal = new T.Vector3(),
    elbow = new T.Vector3(),
    pole = new T.Vector3(),
    brow = new T.Vector3(),
    undo = new T.Quaternion(),
    level = new T.Euler();
  function grab({ s, arm, forearm }, at, [px, py, pz] = [0.5, -1, 0.35]) {
    body.updateWorldMatrix(true, false);
    body.worldToLocal(goal.copy(at)).sub(arm.position);
    const upper = 0.292,
      lower = 0.3,
      reach = Math.min(goal.length(), upper + lower - 0.012);
    goal.normalize();
    const along = (upper * upper - lower * lower + reach * reach) / (2 * reach),
      out = Math.sqrt(Math.max(0, upper * upper - along * along));
    // Elbows point down and a little outwards.
    pole.set(s * px, py, pz).addScaledVector(goal, -pole.dot(goal)).normalize();
    elbow.copy(goal).multiplyScalar(along).addScaledVector(pole, out);
    goal.multiplyScalar(reach).sub(elbow).normalize();
    arm.quaternion.setFromUnitVectors(down, elbow.normalize());
    forearm.quaternion.setFromUnitVectors(down, goal.applyQuaternion(undo.copy(arm.quaternion).invert()));
  }
  // The way from one pose to the next takes a moment.
  const joints = [body, head, ...limbs.flatMap((l) => [l.thigh, l.shin, l.foot, l.arm, l.forearm]), hip],
    shown = joints.map(() => new T.Quaternion());
  let posed = "",
    easing = 0,
    clock = 0,
    height = 0,
    talk = 0; // how far the talking hand is up, eased in and out
  // How far into moving (0 standing, 1 on the move) and how fast (0 walk, 1
  // run, 2 sprint), eased so that nobody snaps from one to the other. The step
  // count stays where it was while they come to a stop.
  let go = 0,
    pace = 0,
    cycle = 0;
  const seed = Math.random() * 10,
    rig = { hip, body, head, limbs };
  const draw = (w, show, time) => {
    root.visible = !!w && show && !w.hidden;
    if (!root.visible) {
      clock = 0;
      return;
    }
    const dt = clock ? Math.max(0, time - clock) : 1;
    clock = time;
    if ((w.pose ?? "") !== posed) {
      posed = w.pose ?? "";
      // A punch is over in a moment, so it gets into its guard faster.
      easing = posed === "punch" ? 0.12 : 0.55;
    }
    for (const j of joints) j.rotation.set(0, 0, 0);
    // In police hands. A walker also counts how long it has been on the move
    // in `held`, which is not the same thing.
    const caught = w.held === true;
    look.carry(!caught);
    look.update(time, { talking: !!w.talking, asleep: w.pose === "asleep" || (w.pose === "down" && (w.fall ?? 1) > 0.5 && !(w.rise > 0)) });
    // A punch: out straight in the first half of the swing, back to the guard
    // in the second.
    const jab = w.pose === "punch" ? Math.sin(Math.PI * Math.min(1, (w.swing ?? 0) / 0.5)) : 0;
    bandage.visible = !!w.bandage;
    const moving = !!w.remaining,
      run = moving && w.run,
      sprint = run && w.sprint;
    talk = dt >= 0.5 ? (w.talking && !moving ? 1 : 0) : talk + ((w.talking && !moving ? 1 : 0) - talk) * (1 - Math.exp(-dt * 6));
    const phase = (w.steps + w.progress) * Math.PI;
    {
      const k = dt >= 0.5 ? 1 : 1 - Math.exp(-dt * 7);
      go += ((moving ? 1 : 0) - go) * k;
      if (moving) {
        pace += ((w.dash || sprint ? 2 : run ? 1 : 0) - pace) * (dt >= 0.5 ? 1 : 1 - Math.exp(-dt * 5));
        cycle = w.steps + w.progress;
      }
      if (go < 0.002) go = 0;
    }
    const curb =
      !road(w.x, w.z) && (w.x < -9 || (district(w.x, w.z) && Math.min(Math.abs(w.x - snap(w.x)), Math.abs(w.z - snap(w.z))) > 9));
    root.position.set(w.x, (curb ? 0.12 : 0.01) + slipHeight(slipAt(w.x, w.z)?.along ?? 0), w.z);
    root.rotation.set(0, w.yaw + (moving ? w.offset : 0), 0);
    if (w.pose === "asleep") {
      // Flat on the back, with the head where the pillow is.
      root.position.set(w.bed.x, w.bed.y, w.bed.z);
      root.rotation.set(Math.PI / 2, w.bed.yaw, 0, "YXZ");
    }
    // Getting up from the ground: sit up first, then feet under and stand.
    const rise = w.pose === "down" ? Math.min(1, Math.max(0, w.rise ?? 0)) : 0,
      sitting = ease01(rise / 0.45),
      standing = ease01((rise - 0.45) / 0.55);
    if (w.pose === "down" && !rise) {
      // Knocked off their feet: over backwards, and flat on the back.
      const t = ease01(w.fall ?? 1);
      root.rotation.set((Math.PI / 2) * t, w.yaw, 0, "YXZ");
      root.position.y += 0.13 * t;
    } else if (rise) {
      // The feet stay where they were; the hips come forward over them.
      const back = (THIGH + SHIN) * (1 - standing);
      root.position.x += Math.sin(w.yaw) * back;
      root.position.z += Math.cos(w.yaw) * back;
    }
    if (w.lift) root.position.y += w.lift;
    // Standing still, the whole body turns to whoever is being aimed at. On the
    // move only the upper half does.
    const aim = w.aim && !caught ? w.aim : null,
      toward = aim ? Math.atan2(w.x - aim.x, w.z - aim.z) : 0;
    if (aim && !moving) root.rotation.y = toward;
    pistol.visible = !!w.armed && !w.down && !caught;
    // Walking, running and standing about: see locomotion.js.
    hip.position.x = 0;
    const stride0 = w.stride ?? gait(w).stride,
      stand = locomote(rig, {
        cycle,
        go,
        pace,
        size: stride0 / (0.74 + 0.36 * Math.min(1, pace) + 0.25 * Math.max(0, pace - 1)),
        time,
        seed,
        booted,
      });
    for (const { s, thigh, shin, foot, arm, forearm, hand, cuff } of limbs) {
      const stride = moving ? s * Math.cos(phase) : 0;
      const flex = moving ? Math.max(0, s * Math.sin(phase)) : 0;
      cuff.visible = w.pose === "cuffed" || w.pose === "table";
      if (hand.userData.meter) hand.userData.meter.visible = w.pose === "radar";
      if(w.pose==="radar"){
        arm.rotation.set(s>0 ? .92:.53,0,-s*.19);
        forearm.rotation.set(s>0 ? .58:1.07,0,s>0?-.28:.53);
      } else if (w.pose === "cuffed") {
        // Wrists together behind the back.
        arm.rotation.set(-0.6 - stride * 0.04, 0, s * 0.02);
        forearm.rotation.set(-0.16, 0, -s * 0.74);
      } else if (w.pose === "cuffing") {
        // Both hands on the wrists of the person in front.
        arm.rotation.set(0.5, 0, -s * 0.06);
        forearm.rotation.set(0.62, 0, -s * 0.3);
      } else if (w.pose === "shut") {
        // Both palms against the car door.
        arm.rotation.set(1.05, 0, -s * 0.05);
        forearm.rotation.set(0.35, 0, 0);
      } else if (w.pose === "escort" && s > 0) {
        // A firm grip on their arm.
        arm.rotation.set(0.28, 0, 0.34);
        forearm.rotation.set(0.75, 0, 0.1);
      } else if (w.pose === "ride") {
        // On a motorcycle: knees round the tank, feet back on the pegs. The
        // hands are put on the grips by `reach`.
        thigh.rotation.set(1.02, 0, s * 0.42);
        shin.rotation.x = -1.52;
        foot.rotation.x = 0.42;
        arm.rotation.set(0.9, 0, s * 0.15);
        forearm.rotation.set(0.5, 0, 0);
      } else if (w.pose === "table" || w.pose === "seated") {
        thigh.rotation.x = 1.5;
        shin.rotation.x = -1.45;
        foot.rotation.x = -0.05;
        const lean = w.lean ?? 0;
        arm.rotation.set(0.62 + lean * 0.35, 0, s * (w.pose === "table" ? 0.02 : 0.2));
        forearm.rotation.set(0.93 - lean * 0.3, 0, -s * (w.pose === "table" ? 0.34 : 0.5));
      } else if (w.pose === "surrender") {
        // Hands up, and not quite steady.
        const shake = 0.03 * Math.sin(time * 17 + s);
        arm.rotation.set(2.55 + shake, 0, s * 0.42);
        forearm.rotation.set(0.5, 0, s * 0.12);
      } else if (w.pose === "bagging") {
        // Both hands over the counter, one after the other into the bag.
        const beat = Math.sin(time * 9 + s * 1.4);
        arm.rotation.set(0.95 + 0.16 * beat, 0, -s * 0.05);
        forearm.rotation.set(0.5 - 0.3 * beat, 0, -s * 0.22);
      } else if (w.pose === "smash" && s > 0) {
        // Elbow back, then through the glass.
        const hit = Math.min(1, w.swing ?? 0);
        arm.rotation.set(hit < 0.45 ? 1.9 : 0.75, 0, 0.06);
        forearm.rotation.set(hit < 0.45 ? 1.5 : 0.35, 0, 0);
      } else if (w.pose === "punch") {
        // Fists up by the chin. The right one goes straight out.
        const hit = s > 0 ? jab : 0;
        arm.rotation.set(0.95 + 0.62 * hit, 0, s * (0.32 - 0.24 * hit));
        forearm.rotation.set(1.9 - 1.78 * hit, 0, -s * (0.55 - 0.45 * hit));
      } else if (w.pose === "asleep" || w.pose === "down") {
        thigh.rotation.x = 0.02;
        shin.rotation.x = -0.06;
        foot.rotation.x = 0.3;
        arm.rotation.set(0.05, 0, s * 0.16);
        forearm.rotation.set(0.1, 0, -s * 0.12);
      } else if (w.pose === "propped") {
        // Leaning back against the car, one arm across the ribs.
        thigh.rotation.x = 0.3 + 0.06 * s;
        shin.rotation.x = -0.2;
        foot.rotation.x = -0.08;
        arm.rotation.set(s > 0 ? 0.42 : -0.22, 0, s * (s > 0 ? -0.06 : 0.2));
        forearm.rotation.set(s > 0 ? 1.15 : 0.35, 0, s > 0 ? -1.05 : 0);
      } else if (w.pose === "dizzy") {
        // One hand to the forehead, the other feeling for the car.
        thigh.rotation.x = 0.22;
        shin.rotation.x = -0.26;
        foot.rotation.x = 0.04;
        if (s < 0) {
          arm.rotation.set(-0.3, 0, -0.3);
          forearm.rotation.set(0.3, 0, 0);
        }
      } else if (w.pose === "limp") {
        // The bad leg stays stiff, and an arm stays round the ribs.
        if (s > 0) {
          thigh.rotation.x *= 0.45;
          shin.rotation.x = -0.1 - 0.2 * flex;
          foot.rotation.x = -thigh.rotation.x - shin.rotation.x;
          arm.rotation.set(0.4, 0, -0.06);
          forearm.rotation.set(1.15, 0, -1.05);
        }
      } else if (w.pose === "inspect") {
        // Hands on the head, then bending down to see how bad it is.
        const t = (time * 0.5) % 2;
        if (t > 1) {
          arm.rotation.set(0.75, 0, s * 0.1);
          forearm.rotation.set(0.35, 0, 0);
          thigh.rotation.x = 0.5;
          shin.rotation.x = -0.75;
          foot.rotation.x = 0.25;
        }
      } else if (w.pose === "rant") {
        // Arms out wide, then a finger at whoever did this.
        const t = (time * 0.62 + s * 0.04) % 2,
          jab = 0.16 * Math.sin(time * 11);
        if (t < 1) {
          arm.rotation.set(0.62 + 0.12 * Math.sin(time * 5), 0, s * 0.62);
          forearm.rotation.set(0.85 + 0.2 * Math.sin(time * 5 + s), 0, s * 0.35);
        } else if (s > 0) {
          arm.rotation.set(1.3 + jab, 0, 0.02);
          forearm.rotation.set(0.28 - jab, 0, 0);
        } else {
          arm.rotation.set(-0.12, 0, -0.5);
          forearm.rotation.set(0.5, 0, 1.15);
        }
      } else if (w.pose === "film") {
        // A phone held up in both hands.
        arm.rotation.set(1.02 + 0.02 * Math.sin(time * 1.3), 0, -s * 0.16);
        forearm.rotation.set(0.82, 0, -s * 0.3);
      } else if (w.pose === "phone" && s < 0) {
        arm.rotation.set(0.2 + 0.1 * Math.sin(time * 2.2), 0, -0.2);
        forearm.rotation.set(0.6 + 0.25 * Math.sin(time * 2.9), 0, 0.1);
      } else if (w.pose === "held still") {
        arm.rotation.set(0.02, 0, s * 0.1);
        forearm.rotation.set(0.12, 0, 0);
      } else if (w.pose === "kneel") {
        // On one knee.
        thigh.rotation.x = s > 0 ? 0.12 : 1.5;
        shin.rotation.x = s > 0 ? -1.72 : -1.42;
        foot.rotation.x = s > 0 ? 0.2 : -0.08;
      } else if (w.pose === "hurt") {
        // Down on the ground, one leg stretched out, holding on to it.
        thigh.rotation.x = s > 0 ? 1.42 : 1.95;
        shin.rotation.x = s > 0 ? -0.06 : -1.75;
        foot.rotation.x = s > 0 ? 0.1 : -0.18;
        arm.rotation.set(s > 0 ? 0.62 : -0.62, 0, s * (s > 0 ? 0.02 : 0.3));
        forearm.rotation.set(s > 0 ? 0.42 : 0.12, 0, s > 0 ? -0.2 : 0);
      } else if (w.pose === "lift") {
        thigh.rotation.x = 0.62;
        shin.rotation.x = -0.98;
        foot.rotation.x = 0.36;
      } else if (w.pose === "waiting") {
        // Hands folded at the belt.
        arm.rotation.set(0.16, 0, s * 0.12);
        forearm.rotation.set(0.95, 0, -s * 0.85);
      }
      // Talk with the right hand: it eases up into a loose open palm and
      // stays there, with a small beat now and then on a stressed word and
      // quiet stretches in between, never a steady pump. Point when insulted.
      if (s > 0 && talk > 0.01) {
        const seated = w.pose === "seated",
          t = time + seed,
          phrase = Math.max(0, Math.sin(t * 0.83) + 0.6 * Math.sin(t * 0.31 + 1.7) - 0.45),
          beat = Math.min(1, phrase) * Math.max(0, Math.sin(t * 2.6) * Math.sin(t * 1.07 + 0.4));
        arm.rotation.x += talk * ((seated ? 0.03 : 0.14) + 0.06 * beat);
        forearm.rotation.x += talk * ((seated ? 1.08 : 1.02) + 0.16 * beat - forearm.rotation.x);
        forearm.rotation.z *= 1 - 0.55 * talk;
      }
      if (s > 0 && w.point > 0 && !moving) {
        const up = Math.min(1, w.point * 2);
        arm.rotation.x += (1.32 - arm.rotation.x) * up;
        forearm.rotation.x += (0.16 - forearm.rotation.x) * up;
        forearm.rotation.z *= 1 - up;
      }
    }
    if (w.point > 0) w.point -= 1 / 90;
    // Hands that are full: not while running, fighting or under arrest.
    const free = !w.pose && !caught && !aim && !w.armed && pace < 0.5 && !(w.air > 0),
      reading = who.carry === "phone" && free && !w.umbrella && !w.look;
    {
      cup.visible = who.carry === "cup" && free && !w.umbrella;
      bag.visible = who.carry === "bag" && w.pose !== "asleep" && w.pose !== "down";
      // Which way the palms turn, and what the fingers hold.
      const [turn, leftGrip, rightGrip] = palms[w.pose] ?? [0.4, "relaxed", "relaxed"],
        busy = aim || w.hold;
      limbs.forEach(({ s, hand }, i) => {
        hand.rotation.y = s * (busy ? 0.1 : s > 0 && w.point > 0 ? 0.75 : s > 0 ? turn + (0.75 - turn) * talk : turn);
        look.grip(i, busy || (s > 0 && pistol.visible) ? "grip" : s > 0 && w.point > 0 ? "flat" : s > 0 ? (cup.visible || (w.umbrella && free) ? "grip" : rightGrip) : bag.visible ? "grip" : leftGrip);
      });
      const at = (l, y, x = 0, z = 0) => root.worldToLocal(l.hand.localToWorld(goal.set(x, y, z)));
      const [left, right] = limbs;
      if (cup.visible || reading || (w.umbrella && free)) {
        const lift = 0.04 * Math.sin(time * 1.7);
        if (w.umbrella) {
          right.arm.rotation.set(0.62, 0, 0.1);
          right.forearm.rotation.set(1.62, 0, -0.16);
        } else {
          right.arm.rotation.set(0.3 + 0.4 * lift, 0, 0.1);
          right.forearm.rotation.set((reading ? 1.55 : 1.28) + lift, 0, -0.42);
        }
        right.hand.rotation.y = reading ? 0.35 : 0.1;
      }
      if (reading) head.rotation.x -= 0.34;
      if (cup.visible || bag.visible) root.updateMatrixWorld(true);
      if (cup.visible) cup.position.copy(at(right, -0.345, -0.032, -0.012));
      if (bag.visible) {
        left.arm.rotation.x *= 0.45;
        left.forearm.rotation.x *= 0.4;
        left.arm.rotation.z -= 0.07;
        root.updateMatrixWorld(true);
        bag.position.copy(at(left, -0.352, 0.012, 0));
        bag.rotation.x = 0.35 * left.arm.rotation.x;
      }
      // Whoever comes past gets a look.
      if (w.look && !w.pose) {
        head.rotation.y += w.look;
        head.rotation.x += 0.04;
      }
      mobile.rotation.z = w.pose === "film" ? Math.PI / 2 : 0;
      if (w.pose === "film") mobile.position.set(-0.085, -0.375, -0.02);
      else mobile.position.set(-0.03, -0.35, -0.012);
    }
    const seated = w.pose === "table" || w.pose === "seated" || w.pose === "ride",
      // A small nod that comes and goes with the sentence, not a bobble.
      nod = talk * 0.03 * Math.sin((time + seed) * 2.3) * (0.4 + 0.6 * Math.abs(Math.sin((time + seed) * 0.7)));
    if (w.pose === "ride") {
      // Tucked forward over the tank, eyes on the road.
      body.rotation.x = -0.42;
      head.rotation.x = 0.34;
    } else if (seated) {
      body.rotation.x = -0.1 - 0.22 * (w.lean ?? 0) + 0.008 * Math.sin(time * 1.7);
      head.rotation.x = -body.rotation.x * 0.5 + nod;
    } else head.rotation.x += nod;
    if (w.pose === "kneel") {
      body.rotation.x = -0.56 + 0.025 * Math.sin(time * 2.1);
      head.rotation.x = -0.18;
    } else if (w.pose === "hurt") {
      body.rotation.x = 0.16 + 0.05 * Math.sin(time * 2.6);
      head.rotation.set(-0.3 + 0.07 * Math.sin(time * 1.3), 0.16 * Math.sin(time * 0.8), 0);
    } else if (w.pose === "lift") {
      body.rotation.x = -0.62 + 0.5 * Math.min(1, (w.reach?.[0].y ?? 0) / 0.9);
    } else if (w.pose === "push") body.rotation.x -= 0.1;
    else if (w.pose === "propped") {
      // Breathing hard.
      body.rotation.x = -0.3 + 0.035 * Math.sin(time * 3.1);
      head.rotation.set(-0.3 + 0.05 * Math.sin(time * 0.9), 0.22 * Math.sin(time * 0.6), 0);
    } else if (w.pose === "dizzy") {
      body.rotation.set(-0.12, 0, 0.05 * Math.sin(time * 1.6));
      head.rotation.set(-0.32, 0.1 * Math.sin(time * 1.1), 0);
    } else if (w.pose === "limp") {
      body.rotation.x = -0.24;
      body.rotation.z = moving ? 0.07 * Math.sin(phase) : 0;
      head.rotation.x = -0.02;
    } else if (w.pose === "inspect") {
      const bent = (time * 0.5) % 2 > 1;
      body.rotation.x = bent ? -0.55 : -0.04;
      head.rotation.set(bent ? 0.1 : -0.28, 0.25 * Math.sin(time * 1.4), bent ? 0 : 0.05 * Math.sin(time * 3));
    } else if (w.pose === "rant") {
      body.rotation.x = -0.1 + 0.04 * Math.sin(time * 5);
      head.rotation.x = 0.04 + 0.05 * Math.sin(time * 7);
    } else if (w.pose === "film") head.rotation.x = -0.05;
    else if (w.pose === "punch") {
      // The shoulder goes in with the fist.
      body.rotation.y += 0.42 * jab;
      head.rotation.y -= 0.3 * jab;
      body.rotation.x -= 0.06 + 0.05 * jab;
    }
    shade.visible = !seated && w.pose !== "asleep" && w.pose !== "down" && !w.lift;
    const bent = w.pose === "inspect" && (time * 0.5) % 2 > 1;
    const low = { kneel: 0.5, lift: 0.8, hurt: 0.15 }[w.pose] ?? (bent ? 0.84 : undefined);
    hip.position.y = low ?? (seated ? 0.545 : stand);
    // Poses that put the legs somewhere of their own sit square on the hips.
    if (low !== undefined || seated || /^(asleep|down|propped|dizzy)$/.test(w.pose ?? "")) {
      hip.rotation.set(0, 0, 0);
      hip.position.x = 0;
      body.rotation.z = 0;
    }
    if (rise) {
      const tuck = Math.sin(Math.PI * standing);
      for (const { s, thigh, shin, foot, arm, forearm } of limbs) {
        thigh.rotation.set(1.5 * (1 - standing) + 0.45 * tuck, 0, s * 0.05);
        shin.rotation.set(-1.9 * tuck, 0, 0);
        foot.rotation.set(Math.max(-0.8, Math.min(0.48, -(thigh.rotation.x + shin.rotation.x))) * standing, 0, 0);
        // Hands behind on the ground to sit up, then on the knees to stand.
        arm.rotation.set(-0.55 * (1 - sitting) + (0.75 * tuck - 0.1) * sitting, 0, s * 0.18);
        forearm.rotation.set(0.15 + 0.6 * tuck, 0, 0);
      }
      body.rotation.x = (Math.PI / 2) * (1 - sitting) - 0.55 * tuck;
      head.rotation.x = -0.35 * (1 - sitting) + 0.2 * tuck;
      hip.position.y = 0.12 + (stand - 0.12) * standing;
    }
    // A jump: legs tuck up on the way, reach down for the ground, then the knees
    // take the landing.
    const air = w.air > 0 ? w.air : 0;
    if (air || w.land > 0) {
      const up = air ? Math.min(1, (w.airTime ?? 0) / 0.16) : 0,
        reaching = air && w.vy < 0 ? Math.min(1, -w.vy / 3.2) : 0,
        tuck = up * (1 - 0.65 * reaching),
        // The knees give most a moment after touching down, then straighten.
        give = air ? 0 : 0.85 * Math.sin(Math.PI * Math.min(1, Math.max(0, 1 - w.land)));
      hip.rotation.set(0, hip.rotation.y * (1 - up), 0);
      hip.position.x *= 1 - up;
      let ground = 0;
      for (const { s, thigh, shin, foot, arm, forearm } of limbs) {
        const lead = s > 0 ? 1 : 0.6;
        thigh.rotation.set(thigh.rotation.x + (0.95 * lead - thigh.rotation.x) * tuck + 0.68 * give, 0, s * 0.04 * tuck);
        shin.rotation.set(shin.rotation.x + (-1.45 * lead - shin.rotation.x) * tuck - 1.25 * give, 0, 0);
        const sole = thigh.rotation.x + shin.rotation.x;
        foot.rotation.set(air ? foot.rotation.x + (-0.35 - foot.rotation.x) * tuck : Math.max(-0.8, Math.min(0.48, -sole)), 0, 0);
        ground = Math.max(ground, THIGH * Math.cos(thigh.rotation.x) + SHIN * Math.cos(thigh.rotation.x + shin.rotation.x));
        if (!w.pose && !aim) {
          // Arms swing up with the jump and out for balance.
          const lift = Math.max(tuck, give * 0.5);
          arm.rotation.set(arm.rotation.x + ((s > 0 ? 0.5 : 0.38) - arm.rotation.x) * lift, 0, s * (0.105 + 0.42 * lift));
          forearm.rotation.set(forearm.rotation.x + (0.8 - forearm.rotation.x) * lift, 0, 0);
        }
      }
      body.rotation.x += -0.1 * tuck - 0.3 * give;
      head.rotation.x += 0.08 * tuck + 0.18 * give;
      hip.position.y = air ? stand : ground + SOLE;
    }
    root.position.y += air;
    shade.position.y = 0.013 - air;
    shade.scale.setScalar(1 - Math.min(0.45, air * 0.6));
    if (w.duck) {
      // Bend at the knees and the waist to get under the roof of a car.
      body.rotation.x -= 0.95 * w.duck;
      head.rotation.x -= 0.25 * w.duck;
      let low = 0;
      for (const { thigh, shin, foot } of limbs) {
        thigh.rotation.x = 1.05 * w.duck;
        shin.rotation.x = -1.65 * w.duck;
        foot.rotation.x = 0.6 * w.duck;
        low = 0.43 * Math.cos(1.05 * w.duck) + 0.417 * Math.cos(0.6 * w.duck);
      }
      hip.position.y = low + 0.099;
    }
    // Hands that have to end up at the head: to hold it, or a phone to the ear.
    const toHead = (limb, x, y, z) => {
      head.updateWorldMatrix(true, false);
      grab(limb, head.localToWorld(brow.set(x, y, z)), w.pose === "phone" ? [0.75, -0.8, -0.55] : undefined);
    };
    if (w.pose === "dizzy") toHead(limbs[1], 0.05, 0.2, -0.13);
    else if (w.pose === "phone") toHead(limbs[1], 0.112, 0.07, -0.035);
    else if (w.pose === "inspect" && !bent) for (const limb of limbs) toHead(limb, limb.s * 0.085, 0.262, 0.01);
    if (aim) {
      // Both hands up at eye level, arms straight, sights on them.
      const twist = Math.max(-1.35, Math.min(1.35, Math.atan2(Math.sin(toward - root.rotation.y), Math.cos(toward - root.rotation.y))));
      body.rotation.y = twist;
      body.rotation.x = -0.06;
      head.rotation.set(0, 0, 0);
      for (const limb of limbs) {
        const a = toward;
        brow.set(w.x - Math.sin(a) * 0.5, root.position.y + 1.43 - (limb.s < 0 ? 0.03 : 0), w.z - Math.cos(a) * 0.5);
        brow.x += Math.cos(a) * (limb.s < 0 ? -0.015 : 0.03);
        brow.z -= Math.sin(a) * (limb.s < 0 ? -0.015 : 0.03);
        grab(limb, brow);
      }
    }
    mobile.visible = reading || w.pose === "phone" || w.pose === "film";
    if (w.reach) limbs.forEach((limb, i) => w.reach[i] && grab(limb, w.reach[i]));
    const held = w.hold?.marks;
    if (held) {
      if (w.pose === "cuffing") for (const limb of limbs) grab(limb, held.wrists[limb.s > 0 ? 1 : 0]);
      else if (w.pose === "escort") grab(limbs[1], held.elbow);
      else if (w.pose === "guide") {
        grab(limbs[1], held.head);
        grab(limbs[0], held.elbow);
      }
    }
    easing = Math.max(0, easing - dt);
    const follow = easing && dt < 0.5 ? 1 - Math.exp(-dt * (posed === "punch" ? 45 : 10)) : 1;
    joints.forEach((j, i) => {
      if (follow < 1) j.quaternion.slerpQuaternions(shown[i], j.quaternion, follow);
      shown[i].copy(j.quaternion);
    });
    if (follow < 1) hip.position.y = height + (hip.position.y - height) * follow;
    height = hip.position.y;
    // The sights stay level, whatever the wrist has to do for it.
    if (pistol.visible && aim) {
      limbs[1].hand.updateWorldMatrix(true, false);
      limbs[1].hand.getWorldQuaternion(undo).invert();
      pistol.quaternion.setFromEuler(level.set(Math.PI / 2, toward, 0, "YXZ")).premultiply(undo);
    } else pistol.quaternion.identity();
    // Where somebody else can take hold of them.
    if (caught) {
      const m = (w.marks ??= { wrists: [new T.Vector3(), new T.Vector3()], elbow: new T.Vector3(), head: new T.Vector3() });
      limbs.forEach(({ forearm }, i) => {
        forearm.updateWorldMatrix(true, false);
        forearm.localToWorld(m.wrists[i].set(0, -0.2, 0.03));
      });
      limbs[0].arm.localToWorld(m.elbow.set(-0.03, -0.2, 0.03));
      head.updateWorldMatrix(true, false);
      head.localToWorld(m.head.set(0, 0.3, 0.02));
    }
  };
  // The head joint, for something worn over the head, like a bike helmet.
  draw.head = head;
  return draw;
}
