import { wardrobe } from "./wardrobe.js";
import { criminal } from "./mode.js";
import { world, region } from "./world.js";
import { district, road, snap } from "./navigation.js";
import { slipAt, slipHeight } from "./river.js";
import * as T from "three";
import { mergeGeometries } from "three/addons/utils/BufferGeometryUtils.js";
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
const jacketCloth = new T.MeshStandardMaterial({ color: jackets[0][1], roughness: 0.86 });
export const wear = (index) => jacketCloth.color.setHex(jackets[index % jackets.length][1]);

// Paramedics wear what they wear where the player is.
const scrubs = { uk: 0x1c5a3a, us: 0x1b2a47, pk: 0xa3272b, in: 0x2a5d8f }[region];

// Parts that never move against each other become one, so a whole person is a
// few dozen draws instead of two hundred.
function fuse(root, keep) {
  const groups = [];
  root.traverse((o) => o.isGroup && groups.push(o));
  for (const group of groups) {
    const sets = new Map();
    for (const mesh of group.children)
      if (mesh.isMesh && !mesh.isInstancedMesh && !keep.includes(mesh) && !mesh.children.length) {
        const key = mesh.material.uuid + mesh.castShadow;
        if (!sets.has(key)) sets.set(key, []);
        sets.get(key).push(mesh);
      }
    for (const meshes of sets.values()) {
      if (meshes.length < 2) continue;
      const [first] = meshes;
      const one = new T.Mesh(
        mergeGeometries(
          meshes.map((mesh) => {
            mesh.updateMatrix();
            const g = mesh.geometry.index ? mesh.geometry.toNonIndexed() : mesh.geometry.clone();
            for (const name of Object.keys(g.attributes)) if (!["position", "normal", "uv"].includes(name)) g.deleteAttribute(name);
            return g.applyMatrix4(mesh.matrix);
          }),
        ),
        first.material,
      );
      one.castShadow = first.castShadow;
      one.receiveShadow = first.receiveShadow;
      group.remove(...meshes);
      group.add(one);
    }
  }
}

export function pedestrian(scene, outfit = "") {
  const police = outfit === "police",
    inmate = outfit === "inmate",
    clerk = outfit === "clerk",
    medic = outfit === "medic",
    // The player is whoever was picked at the start.
    worn = wardrobe[outfit || (criminal ? "criminal" : "")],
    masked = !!worn?.mask,
    plain = inmate || clerk || medic || (!!worn && !masked);
  // Everybody else is somebody: skin, hair, top and trousers.
  const look = worn?.look;
  const root = new T.Group();
  scene.add(root);
  const fabric = (color, roughness = 0.86) => new T.MeshStandardMaterial({ color, roughness });
  const skin = fabric(look?.[0] ?? 0xb37651),
    hair = fabric(look?.[1] ?? 0x211813),
    shirt = look
      ? fabric(look[2])
      : medic
        ? fabric(scrubs)
      : police
      ? fabric(world.shirt)
      : inmate
        ? fabric(0xe8741f)
        : clerk
          ? fabric(0xe9e6df)
          : outfit.startsWith("passenger")
            ? fabric(jackets[Number(outfit.slice(-1)) % jackets.length][1])
            : jacketCloth,
    trim = fabric(0xffb25a),
    denim = fabric(look?.[3] ?? (medic ? scrubs : police ? 0x131a29 : inmate ? 0xe06a18 : 0x25344b)),
    black = fabric(0x171d26),
    white = fabric(masked ? 0x1b1d22 : 0xf0ece4),
    canvas = fabric(masked ? 0x191b20 : 0x3c5154);
  if (masked) trim.color.setHex(0x2a2d33);
  function joint(parent, x, y, z) {
    const obj = new T.Group();
    obj.position.set(x, y, z);
    parent.add(obj);
    return obj;
  }
  function part(parent, shape, mat, x, y, z) {
    const mesh = new T.Mesh(shape, mat);
    parent.add(mesh);
    mesh.position.set(x, y, z);
    mesh.castShadow = mesh.receiveShadow = true;
    return mesh;
  }
  function oval(parent, mat, x, y, z, w, h, d) {
    const m = part(parent, new T.SphereGeometry(1, 20, 14), mat, x, y, z);
    m.scale.set(w, h, d);
    return m;
  }
  function box(parent, mat, x, y, z, w, h, d, r = 0.02) {
    return part(parent, new RoundedBoxGeometry(w, h, d, 3, r), mat, x, y, z);
  }
  function limb(parent, mat, length, top, bottom, depth = 1) {
    const m = part(parent, new T.CylinderGeometry(top, bottom, length, 18), mat, 0, -length / 2, 0);
    m.scale.z = depth;
    oval(parent, mat, 0, 0, 0, top, top, top * depth);
    oval(parent, mat, 0, -length, 0, bottom, bottom, bottom * depth);
  }
  // Robes, suits and whatever else goes over the top.
  function dress() {
    const { robe, sash, bands, suit, chain, kurta } = worn;
    if (robe ?? kurta) {
      const cloth = fabric(robe ?? kurta, 0.78);
      cloth.side = T.DoubleSide;
      const skirt = part(body, new T.CylinderGeometry(0.185, robe ? 0.31 : 0.215, robe ? 0.92 : 0.52, 28, 1, true), cloth, 0, robe ? -0.36 : -0.16, 0.01);
      skirt.scale.z = 0.8;
      if (robe) {
        // Folds that hang from the shoulders.
        for (const s of [-1, 1])
          for (let i = 0; i < 3; i++) box(body, cloth, s * (0.075 + i * 0.047), 0.2, -0.143 + i * 0.016, 0.022, 0.6, 0.02, 0.008);
        for (const s of [-1, 1]) oval(body, cloth, s * 0.18, 0.42, 0.01, 0.1, 0.085, 0.14);
      }
    }
    if (sash) box(body, fabric(sash), 0.085, 0.26, -0.155, 0.075, 0.48, 0.018, 0.008);
    if (bands) {
      box(body, white, 0, 0.5, -0.1, 0.13, 0.045, 0.05, 0.014);
      for (const s of [-1, 1]) box(body, white, s * 0.02, 0.43, -0.162, 0.032, 0.12, 0.008, 0.003).rotation.z = s * 0.12;
    }
    if (suit) {
      // Shirt, tie and lapels.
      box(body, white, 0, 0.385, -0.137, 0.085, 0.24, 0.018, 0.006);
      box(body, fabric(suit, 0.6), 0, 0.36, -0.15, 0.034, 0.25, 0.01, 0.004);
      box(body, white, 0, 0.5, -0.1, 0.12, 0.04, 0.05, 0.012);
      for (const s of [-1, 1]) {
        const flap = box(body, shirt, s * 0.068, 0.39, -0.148, 0.05, 0.25, 0.016, 0.006);
        flap.rotation.z = -s * 0.16;
      }
    }
    if (chain) {
      const gold = new T.MeshStandardMaterial({ color: 0xe0b64a, roughness: 0.3, metalness: 0.8 });
      const loop = part(body, new T.TorusGeometry(0.085, 0.006, 8, 30), gold, 0, 0.45, -0.1);
      loop.rotation.x = 1.15;
    }
  }
  // Vest, duty belt, badge, shoulder radio and the word on the back.
  function uniform() {
    const gold = new T.MeshStandardMaterial({
      color: 0xf2c14e,
      metalness: 0.7,
      roughness: 0.3,
    });
    const vest = part(
      body,
      // The jacket's own outline, a centimetre further out.
      new T.LatheGeometry(
        [
          [0.185, 0.124],
          [0.206, 0.13],
          [0.207, 0.2],
          [0.22, 0.34],
          [0.233, 0.405],
          [0.23, 0.418],
          [0.205, 0.424],
        ].map(([x, y]) => new T.Vector2(x, y)),
        40,
      ),
      region === "uk" ? fabric(world.police) : black,
      0,
      0,
      0,
    );
    vest.scale.z = 0.74;
    const belt = part(body, new T.CylinderGeometry(0.19, 0.19, 0.055, 28), black, 0, 0.045, 0);
    belt.scale.z = 0.76;
    box(body, gold, 0, 0.045, -0.145, 0.05, 0.036, 0.012, 0.005);
    box(body, gold, -0.085, 0.365, -0.158, 0.044, 0.058, 0.014, 0.01);
    box(body, black, 0.135, 0.405, -0.135, 0.045, 0.085, 0.04, 0.01);
    for (const s of [-1, 1]) box(body, black, s * 0.182, 0.02, 0.02, 0.055, 0.12, 0.1, 0.016);
    const canvas = document.createElement("canvas");
    canvas.width = 256;
    canvas.height = 96;
    const c = canvas.getContext("2d");
    c.fillStyle = "#101722";
    c.fillRect(0, 0, 256, 96);
    c.fillStyle = "#f3f5f8";
    c.font = "900 62px Arial";
    c.textAlign = "center";
    c.fillText("POLICE", 128, 70, 236);
    const map = new T.CanvasTexture(canvas);
    map.colorSpace = T.SRGBColorSpace;
    const word = part(
      body,
      new T.PlaneGeometry(0.25, 0.094),
      new T.MeshStandardMaterial({ map, roughness: 0.8 }),
      0,
      0.33,
      0.172,
    );
    word.castShadow = false;
    const chest = part(body, new T.PlaneGeometry(0.117, 0.044), word.material, 0, 0.343, -0.168);
    chest.rotation.y = Math.PI;
    const tape = fabric(0xbbcdd4, 0.32),
      webbing = fabric(0x283343);
    // Wrap reflective bands around the tapered vest.
    for (const [y, r] of [
      [0.172, 0.21],
      [0.263, 0.216],
    ]) {
      const band = part(body, new T.CylinderGeometry(r + 0.002, r, 0.032, 40, 1, true), tape, 0, y, 0);
      band.scale.z = 0.74;
    }
    box(body, black, 0, 0.229, -0.158, 0.014, 0.211, 0.014, 0.003);
    for (const side of [-1, 1]) {
      box(body, webbing, side * 0.143, 0.445, -0.099, 0.064, 0.143, 0.052, 0.012).rotation.x = 0.28;
      box(body, black, side * 0.179, 0.496, 0, 0.093, 0.027, 0.139, 0.009).rotation.z = -side * 0.32;
      box(body, white, side * 0.19, 0.508, 0, 0.009, 0.014, 0.113, 0.004).rotation.z = -side * 0.32;
      box(body, shirt, side * 0.051, 0.495, -0.107, 0.07, 0.089, 0.028, 0.007).rotation.z = -side * 0.47;
      const pocket = joint(body, side * 0.087, 0.212, -0.144);
      pocket.rotation.y = -side * 0.4;
      box(pocket, webbing, 0, 0, 0, 0.105, 0.106, 0.039, 0.009);
      box(pocket, black, 0, 0.031, -0.02, 0.109, 0.043, 0.013, 0.006);
      oval(pocket, steel, 0, 0.025, -0.029, 0.006, 0.006, 0.003);
    }
    box(body, black, 0, 0.47, -0.127, 0.039, 0.103, 0.021, 0.006);
    box(body, webbing, 0, 0.51, -0.128, 0.045, 0.036, 0.023, 0.006);
    for (let j = 0; j < 4; j++)
      box(body, canvas, 0.135, 0.409 - j * 0.008, -0.156, 0.034, 0.003, 0.003, 0.001);
    box(body, black, 0.151, 0.461, -0.131, 0.007, 0.065, 0.009, 0.002);
    box(body, fabric(0x61edac), 0.13, 0.433, -0.156, 0.012, 0.005, 0.003, 0.001);
    oval(body, denim, -0.085, 0.366, -0.167, 0.017, 0.022, 0.003);
    oval(body, gold, -0.085, 0.366, -0.17, 0.009, 0.013, 0.002);
    // Body camera with lens and recording light.
    box(body, black, 0, 0.283, -0.17, 0.055, 0.06, 0.028, 0.007);
    oval(body, steel, 0, 0.29, -0.185, 0.017, 0.017, 0.004);
    oval(body, fabric(0x102031, 0.14), 0, 0.29, -0.189, 0.013, 0.013, 0.003);
    oval(body, fabric(0xf54434), 0.016, 0.265, -0.185, 0.004, 0.004, 0.002);
  }
  const steel = new T.MeshStandardMaterial({
    color: 0xc9d0d6,
    metalness: 0.85,
    roughness: 0.28,
  });
  let pack = null;
  const hip = joint(root, 0, 0.955, 0),
    body = joint(hip, 0, 0.025, 0);
  oval(hip, denim, 0, 0.002, 0, 0.182, 0.14, 0.134);
  // Contoured bomber jacket with ribbed waist and a folded hood.
  const contour = [
    [0.147, 0],
    [0.173, 0.02],
    [0.176, 0.073],
    [0.195, 0.11],
    [0.188, 0.2],
    [0.205, 0.34],
    [0.222, 0.423],
    [0.214, 0.467],
    [0.16, 0.51],
    [0.093, 0.54],
    [0, 0.54],
  ];
  const jacket = part(
    body,
    new T.LatheGeometry(
      contour.map(([x, y]) => new T.Vector2(x, y)),
      32,
    ),
    shirt,
    0,
    0,
    0,
  );
  jacket.scale.z = 0.72;
  // Hi-vis jacket, the word on the back, a radio and a stethoscope.
  function ambulance() {
    const bright = fabric(region === "us" ? 0xc6f135 : 0xe9ee2f, 0.7),
      tape = fabric(0xd8e2e6, 0.3);
    const vest = part(
      body,
      new T.LatheGeometry(
        [
          [0.187, 0.03],
          [0.203, 0.11],
          [0.2, 0.2],
          [0.216, 0.34],
          [0.23, 0.405],
          [0.226, 0.435],
          [0.2, 0.46],
        ].map(([x, y]) => new T.Vector2(x, y)),
        40,
      ),
      bright,
      0,
      0,
      0,
    );
    vest.scale.z = 0.74;
    for (const y of [0.1, 0.215]) {
      const band = part(body, new T.CylinderGeometry(0.214, 0.211, 0.04, 40, 1, true), tape, 0, y, 0);
      band.scale.z = 0.74;
    }
    const canvas = document.createElement("canvas");
    canvas.width = 256;
    canvas.height = 72;
    const c = canvas.getContext("2d");
    c.fillStyle = region === "us" ? "#1b2a47" : "#174a30";
    c.fillRect(0, 0, 256, 72);
    c.fillStyle = "#f5f8f4";
    c.font = "900 46px Arial";
    c.textAlign = "center";
    c.fillText("PARAMEDIC", 128, 53, 238);
    const map = new T.CanvasTexture(canvas);
    map.colorSpace = T.SRGBColorSpace;
    const ink = new T.MeshStandardMaterial({ map, roughness: 0.7 });
    part(body, new T.PlaneGeometry(0.27, 0.076), ink, 0, 0.335, 0.171).castShadow = false;
    const chest = part(body, new T.PlaneGeometry(0.112, 0.032), ink, 0.085, 0.36, -0.172);
    chest.rotation.y = Math.PI;
    chest.castShadow = false;
    box(body, black, -0.12, 0.385, -0.15, 0.042, 0.085, 0.036, 0.01);
    box(body, black, 0, 0.24, -0.154, 0.012, 0.38, 0.012, 0.003);
    const tube = part(body, new T.TorusGeometry(0.105, 0.008, 8, 28, Math.PI * 1.25), black, 0, 0.44, -0.1);
    tube.rotation.set(0.5, 0, Math.PI * 0.875);
    for (const s of [-1, 1]) {
      box(body, tape, s * 0.14, 0.425, -0.112, 0.04, 0.1, 0.06, 0.01).rotation.x = 0.28;
      box(body, black, s * 0.19, 0.0, 0.01, 0.06, 0.13, 0.12, 0.016);
    }
  }
  if (!police && !plain) oval(body, shirt, 0, 0.455, 0.094, 0.204, 0.093, 0.122);
  oval(body, black, 0, 0.507, 0.049, 0.151, 0.055, 0.132);
  box(body, black, 0, 0.263, -0.141, 0.013, 0.423, 0.011);
  if (police) uniform();
  else if (medic) ambulance();
  else if (worn && !masked && outfit.startsWith("driver")) box(body, shirt, 0, 0.5, -0.1, 0.12, 0.035, 0.05, 0.014);
  else if (inmate) {
    // A number across the back and a pocket on the chest.
    const canvas = document.createElement("canvas");
    canvas.width = 256;
    canvas.height = 96;
    const c = canvas.getContext("2d");
    c.fillStyle = "#1d1a18";
    c.font = "900 66px Arial";
    c.textAlign = "center";
    c.fillText("PC 2217", 128, 72, 240);
    const map = new T.CanvasTexture(canvas);
    map.colorSpace = T.SRGBColorSpace;
    const word = part(
      body,
      new T.PlaneGeometry(0.26, 0.098),
      new T.MeshStandardMaterial({ map, transparent: true, roughness: 0.85 }),
      0,
      0.33,
      0.158,
    );
    word.castShadow = false;
    box(body, denim, -0.085, 0.345, -0.142, 0.075, 0.08, 0.012, 0.006);
  } else if (worn && !masked) dress();
  else if (clerk) {
    // Apron with a name tag.
    box(body, black, 0, 0.2, -0.139, 0.25, 0.36, 0.016, 0.006);
    box(body, trim, 0.06, 0.34, -0.15, 0.06, 0.024, 0.01, 0.004);
  } else {
    pack = joint(body, 0, 0, 0);
    box(pack, canvas, 0, 0.255, 0.162, 0.304, 0.352, 0.146, 0.064);
    box(pack, black, 0, 0.208, 0.232, 0.264, 0.165, 0.045, 0.022);
    box(pack, trim, 0, 0.224, 0.257, 0.078, 0.025, 0.006);
    for (const s of [-1, 1])
      box(pack, canvas, s * 0.141, 0.333, -0.097, 0.05, 0.335, 0.059).rotation.z = -s * 0.09;
  }
  const head = joint(body, 0, 0.528, -0.018);
  oval(head, skin, 0, 0.027, 0, 0.072, 0.113, 0.073);
  let mouth;
  const eyes = [];
  {
    const lip = fabric(0x843e31),
      iris = fabric(0x563321),
      pupil = fabric(0x130f11, 0.25);
    const profile = [
      [0, 0.016],
      [0.044, 0.021],
      [0.069, 0.043],
      [0.088, 0.081],
      [0.104, 0.122],
      [0.108, 0.17],
      [0.102, 0.213],
      [0.082, 0.253],
      [0, 0.278],
    ];
    const jaw = part(
      head,
      new T.LatheGeometry(
        profile.map(([x, y]) => new T.Vector2(x, y)),
        36,
      ),
      skin,
      0,
      0,
      -0.019,
    );
    jaw.scale.z = 1.06;
    // Ease the chin into the cheeks while keeping the mouth on the face.
    const positions = jaw.geometry.attributes.position;
    for (let i = 0; i < positions.count; i++) {
      const y = positions.getY(i);
      positions.setZ(i, positions.getZ(i) - Math.max(0, 0.122 - y) * 0.48);
    }
    jaw.geometry.computeVertexNormals();
    oval(head, skin, 0, 0.134, -0.128, 0.014, 0.037, 0.015);
    oval(head, skin, 0, 0.111, -0.14, 0.018, 0.015, 0.016);
    oval(head, hair, 0, 0.16, 0.034, 0.109, 0.129, 0.094);
    // Under a mask there is no face at all.
    for (const s of masked ? [] : [-1, 1]) {
      oval(head, skin, s * 0.105, 0.123, 0, 0.018, 0.034, 0.021);
      oval(head, lip, s * 0.119, 0.124, -0.004, 0.005, 0.02, 0.011);
      oval(head, hair, s * 0.101, 0.173, 0.002, 0.01, 0.04, 0.028);
      oval(head, skin, s * 0.013, 0.106, -0.136, 0.012, 0.009, 0.012);
      oval(head, lip, s * 0.011, 0.102, -0.146, 0.005, 0.002, 0.003);
      const eye = joint(head, s * 0.041, 0.146, -0.122);
      eye.rotation.y = -s * 0.34;
      eyes.push(eye);
      oval(eye, white, 0, 0, 0, 0.022, 0.0095, 0.006);
      oval(eye, iris, 0, 0, -0.004, 0.009, 0.009, 0.004);
      oval(eye, pupil, 0, 0, -0.008, 0.005, 0.006, 0.002);
      oval(eye, white, 0.003, 0.003, -0.01, 0.002, 0.002, 0.001);
      oval(eye, hair, 0, 0.008, -0.002, 0.022, 0.002, 0.003);
      oval(head, hair, s * 0.042, 0.168, -0.125, 0.027, 0.0055, 0.005).rotation.set(0, -s * 0.38, s * 0.1);
    }
    if (!masked) oval(head, lip, 0, 0.077, -0.132, 0.03, 0.005, 0.005);
    mouth = oval(head, pupil, 0, 0.074, -0.136, 0.028, 0.002, 0.003);
    oval(head, lip, 0, 0.069, -0.131, 0.025, 0.005, 0.005);
  }
  if (police) {
    const peak = fabric(0x131924, 0.35);
    oval(head, peak, 0, 0.202, -0.117, 0.115, 0.009, 0.084).rotation.x = -0.095;
    const crown = part(head, new T.CylinderGeometry(0.141, 0.115, 0.067, 40), denim, 0, 0.254, 0);
    crown.scale.z = 1.1;
    crown.rotation.x = 0.13;
    oval(head, denim, 0, 0.281, 0, 0.143, 0.032, 0.156).rotation.x = 0.13;
    const band = part(head, new T.CylinderGeometry(0.12, 0.117, 0.039, 40), black, 0, 0.222, 0);
    band.scale.z = 1.14;
    if (region === "uk") {
      const checks = new T.InstancedMesh(new T.BoxGeometry(0.012, 0.01, 0.003), white, 64);
      const tile = new T.Object3D();
      for (let j = 0; j < 64; j++) {
        const a = (j * Math.PI) / 32;
        tile.position.set(0.12 * Math.sin(a), 0.219 + (j % 2) * 0.01, 0.137 * Math.cos(a));
        tile.rotation.y = a;
        tile.updateMatrix();
        checks.setMatrixAt(j, tile.matrix);
      }
      head.add(checks);
    }
    const badge = part(head, new T.CylinderGeometry(0.026, 0.026, 0.005, 8), trim, 0, 0.26, -0.146);
    badge.rotation.x = Math.PI / 2;
    oval(head, denim, 0, 0.26, -0.15, 0.017, 0.018, 0.004);
    oval(head, trim, 0, 0.26, -0.155, 0.01, 0.012, 0.003);
  } else {
    // Hair over the crown, the back of the head and around the ears.
    oval(head, hair, 0, 0.196, 0.018, 0.114, 0.106, 0.116);
    oval(head, hair, 0, 0.128, 0.058, 0.1, 0.085, 0.07);
    if (worn?.long) {
      oval(head, hair, 0, 0.1, 0.07, 0.115, 0.16, 0.06);
      for (const s of [-1, 1]) oval(head, hair, s * 0.104, 0.1, 0.022, 0.026, 0.115, 0.05);
    }
    if (worn?.beard) {
      oval(head, hair, 0, 0.05, -0.098, 0.066, 0.042, 0.04);
      for (const s of [-1, 1]) oval(head, hair, s * 0.08, 0.075, -0.052, 0.022, 0.052, 0.045);
      oval(head, hair, 0, 0.092, -0.14, 0.036, 0.0065, 0.008);
    }
    if (worn?.headset) {
      const band = part(head, new T.TorusGeometry(0.122, 0.009, 8, 26, Math.PI), black, 0, 0.17, 0);
      band.rotation.z = 0;
      for (const s of [-1, 1]) box(head, black, s * 0.122, 0.135, 0, 0.026, 0.07, 0.06, 0.012);
      const boom = box(head, black, 0.09, 0.08, -0.09, 0.008, 0.008, 0.12, 0.003);
      boom.rotation.y = 0.5;
    }
    if (worn?.wig) {
      // Horsehair: rolled curls down the sides and a frizzed crown.
      oval(head, hair, 0, 0.222, 0.005, 0.124, 0.085, 0.134);
      for (const s of [-1, 1])
        for (let i = 0; i < 4; i++) {
          const curl = part(head, new T.CapsuleGeometry(0.019, 0.055, 4, 10), hair, s * 0.122, 0.2 - i * 0.04, 0.012);
          curl.rotation.x = Math.PI / 2;
        }
    }
    if (masked) {
      // A smooth hood, and a hem where it meets the collar.
      oval(head, hair, 0, 0.15, -0.02, 0.116, 0.138, 0.126);
      part(head, new T.CylinderGeometry(0.08, 0.1, 0.06, 24), hair, 0, 0.0, 0.004);
    } else if (!plain) {
      // Baseball cap.
      oval(head, denim, 0, 0.222, 0.004, 0.12, 0.088, 0.126);
      const brim = oval(head, denim, 0, 0.212, -0.142, 0.088, 0.009, 0.092);
      brim.rotation.x = -0.14;
      oval(head, denim, 0, 0.309, 0.004, 0.012, 0.006, 0.012);
      for (const s of [-1, 0, 1]) box(head, black, s * 0.05, 0.262 - Math.abs(s) * 0.01, -0.098 + Math.abs(s) * 0.012, 0.002, 0.06, 0.004, 0.001).rotation.x = -0.6;
    }
  }
  // A bandage round the head, for those who needed one.
  const bandage = new T.Group();
  if (look || police) {
    const wrap = part(bandage, new T.CylinderGeometry(0.119, 0.116, 0.042, 32), white, 0, 0.196, 0.004);
    wrap.scale.z = 1.12;
    wrap.rotation.x = 0.1;
    box(bandage, white, 0.055, 0.2, -0.118, 0.05, 0.05, 0.02, 0.006);
  }
  bandage.visible = false;
  head.add(bandage);
  // Disposable gloves.
  const palm = masked ? black : medic ? fabric(0x3b74d6, 0.5) : skin;
  const limbs = [];
  for (const s of [-1, 1]) {
    const thigh = joint(hip, s * 0.094, 0, 0);
    limb(thigh, denim, 0.43, 0.096, 0.073, 1.14);
    const shin = joint(thigh, 0, -0.43, 0);
    limb(shin, denim, 0.417, 0.074, 0.054, 1.06);
    const foot = joint(shin, 0, -0.417, 0);
    box(foot, black, 0, -0.013, -0.038, 0.137, 0.13, 0.259, 0.058);
    box(foot, police ? black : white, 0, -0.077, -0.043, 0.145, 0.042, 0.274, 0.017);
    for (let j = 0; j < 3; j++)
      box(foot, police ? black : white, 0, 0.037 - j * 0.008, -0.058 - j * 0.023, 0.094, 0.01, 0.012);
    const arm = joint(body, s * 0.218, 0.422, 0);
    limb(arm, shirt, 0.292, 0.086, 0.062);
    if (police) {
      box(arm, denim, s * 0.081, -0.09, 0, 0.014, 0.086, 0.082, 0.006);
      oval(arm, trim, s * 0.089, -0.088, 0, 0.005, 0.029, 0.026);
      oval(arm, denim, s * 0.093, -0.088, 0, 0.003, 0.021, 0.018);
      part(arm, new T.CylinderGeometry(0.078, 0.075, 0.026, 18), denim, 0, -0.166, 0);
      box(thigh, denim, s * 0.084, -0.218, 0, 0.035, 0.146, 0.151, 0.01);
    }
    arm.rotation.z = s * 0.105;
    const forearm = joint(arm, 0, -0.292, 0);
    limb(forearm, shirt, 0.235, 0.065, 0.048);
    part(forearm, new T.CylinderGeometry(0.051, 0.049, 0.058, 16), black, 0, -0.23, 0);
    oval(forearm, palm, 0, -0.313, -0.007, 0.044, 0.084, 0.052);
    oval(forearm, palm, -s * 0.026, -0.303, -0.048, 0.022, 0.043, 0.019);
    if(police && s===1){
      const meter=joint(forearm,0,-.324,-.067);
      meter.rotation.x=-1.5;
      box(meter,black,0,0,0,.089,.106,.17,.015);
      box(meter,trim,0,.005,-.045,.094,.099,.026,.007);
      oval(meter,canvas,0,.005,-.09,.036,.036,.01);
      box(meter,fabric(0x62d9ae),0,.005,.087,.064,.04,.006,.002);
      forearm.userData.meter=meter;
    }
    // Handcuffs, only there when the pose asks for them.
    const cuff = new T.Group();
    for (const y of [-0.262, -0.274]) {
      const loop = new T.Mesh(new T.TorusGeometry(0.05, 0.008, 8, 24), steel);
      loop.rotation.x = Math.PI / 2;
      loop.position.y = y;
      cuff.add(loop);
    }
    if (s > 0)
      for (let j = 1; j < 5; j++) {
        const link = new T.Mesh(new T.TorusGeometry(0.012, 0.0035, 6, 14), steel);
        link.position.set(-0.05 - j * 0.017, -0.268, 0);
        link.rotation.x = j % 2 ? 0 : Math.PI / 2;
        cuff.add(link);
      }
    cuff.visible = false;
    forearm.add(cuff);
    limbs.push({ s, thigh, shin, foot, arm, forearm, cuff });
  }
  const shade = part(
    root,
    new T.PlaneGeometry(1.04, 1.34),
    new T.ShaderMaterial({
      transparent: true,
      depthWrite: false,
      vertexShader:
        "varying vec2 st;void main(){st=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
      fragmentShader:
        "varying vec2 st;void main(){float d=length(st-.5);gl_FragColor=vec4(.015,.02,.035,.46*(1.-smoothstep(.0,.5,d)));}",
    }),
    0,
    0.013,
    0,
  );
  shade.castShadow = false;
  shade.rotation.x = -Math.PI / 2;
  // A phone in the right hand, for whoever needs one.
  const mobile = part(limbs[1].forearm, new T.BoxGeometry(0.075, 0.15, 0.011), new T.MeshStandardMaterial({ color: 0x11141a, roughness: 0.25, metalness: 0.4 }), 0.0, -0.35, -0.045);
  mobile.visible = false;
  // A pistol along the right forearm, so it points wherever the arm does.
  const pistol = new T.Group();
  {
    const metal = new T.MeshStandardMaterial({ color: 0x1b1d21, roughness: 0.35, metalness: 0.7 }),
      piece = (w, h, d, y, z) => {
        const m = new T.Mesh(new RoundedBoxGeometry(w, h, d, 2, 0.006), metal);
        m.position.set(0, y, z);
        m.castShadow = true;
        pistol.add(m);
      };
    piece(0.03, 0.2, 0.036, -0.09, -0.03); // the slide
    piece(0.024, 0.15, 0.03, -0.07, 0.0); // the frame
    piece(0.028, 0.045, 0.1, -0.005, 0.035); // the grip
    piece(0.012, 0.03, 0.03, -0.055, 0.03); // the trigger guard
    pistol.position.set(0, -0.34, -0.02);
    limbs[1].forearm.add(pistol);
    pistol.visible = false;
  }
  fuse(root, [shade, mouth, mobile]);
  // Bend an arm so that its hand ends up at a point in the world.
  const down = new T.Vector3(0, -1, 0),
    goal = new T.Vector3(),
    elbow = new T.Vector3(),
    pole = new T.Vector3(),
    brow = new T.Vector3(),
    undo = new T.Quaternion();
  function grab({ s, arm, forearm }, at) {
    body.updateWorldMatrix(true, false);
    body.worldToLocal(goal.copy(at)).sub(arm.position);
    const upper = 0.292,
      lower = 0.3,
      reach = Math.min(goal.length(), upper + lower - 0.012);
    goal.normalize();
    const along = (upper * upper - lower * lower + reach * reach) / (2 * reach),
      out = Math.sqrt(Math.max(0, upper * upper - along * along));
    // Elbows point down and a little outwards.
    pole.set(s * 0.5, -1, 0.35).addScaledVector(goal, -pole.dot(goal)).normalize();
    elbow.copy(goal).multiplyScalar(along).addScaledVector(pole, out);
    goal.multiplyScalar(reach).sub(elbow).normalize();
    arm.quaternion.setFromUnitVectors(down, elbow.normalize());
    forearm.quaternion.setFromUnitVectors(down, goal.applyQuaternion(undo.copy(arm.quaternion).invert()));
  }
  // The way from one pose to the next takes a moment.
  const joints = [body, head, ...limbs.flatMap((l) => [l.thigh, l.shin, l.foot, l.arm, l.forearm])],
    shown = joints.map(() => new T.Quaternion());
  let posed = "",
    easing = 0,
    clock = 0,
    height = 0;
  return (w, show, time) => {
    root.visible = !!w && show && !w.hidden;
    if (!root.visible) {
      clock = 0;
      return;
    }
    const dt = clock ? Math.max(0, time - clock) : 1;
    clock = time;
    if ((w.pose ?? "") !== posed) {
      posed = w.pose ?? "";
      easing = 0.55;
    }
    for (const j of joints) j.rotation.set(0, 0, 0);
    if (pack) pack.visible = !w.held;
    bandage.visible = !!w.bandage;
    {
      const blink = 1 - 0.96 * Math.max(0, 1 - Math.abs((time % 4.2) - 3.7) * 11);
      for (const eye of eyes) eye.scale.y = blink;
      mouth.scale.y = w.talking ? 0.004 + 0.003 * Math.sin(time * 21) : 0.002;
    }
    const moving = !!w.remaining,
      run = moving && w.run,
      sprint = run && w.sprint;
    const phase = (w.steps + w.progress) * Math.PI;
    const curb =
      !road(w.x, w.z) && (w.x < -9 || (district(w.x, w.z) && Math.min(Math.abs(w.x - snap(w.x)), Math.abs(w.z - snap(w.z))) > 9));
    root.position.set(w.x, (curb ? 0.12 : 0.01) + slipHeight(slipAt(w.x, w.z)?.along ?? 0), w.z);
    root.rotation.set(0, w.yaw + (moving ? w.offset : 0), 0);
    if (w.pose === "asleep") {
      // Flat on the back, with the head where the pillow is.
      root.position.set(w.bed.x, w.bed.y, w.bed.z);
      root.rotation.set(Math.PI / 2, w.bed.yaw, 0, "YXZ");
    }
    if (w.lift) root.position.y += w.lift;
    // Standing still, the whole body turns to whoever is being aimed at. On the
    // move only the upper half does.
    const aim = w.aim && !w.held ? w.aim : null,
      toward = aim ? Math.atan2(w.x - aim.x, w.z - aim.z) : 0;
    if (aim && !moving) root.rotation.y = toward;
    pistol.visible = !!w.armed && !w.down && !w.held;
    let reach = 0;
    body.rotation.x = sprint ? -0.36 : run ? -0.21 : moving ? -0.068 : -0.016 + 0.009 * Math.sin(time * 2);
    body.rotation.y = moving ? 0.115 * Math.cos(phase) : 0;
    head.rotation.x = -body.rotation.x * 0.67;
    for (const { s, thigh, shin, foot, arm, forearm, cuff } of limbs) {
      const stride = moving ? s * Math.cos(phase) : 0;
      const flex = moving ? Math.max(0, s * Math.sin(phase)) : 0;
      const knee = 0.095 + flex * (sprint ? 1.72 : run ? 1.34 : 0.78);
      thigh.rotation.x = 0.05 - stride * (sprint ? 0.95 : run ? 0.69 : 0.425) + flex * (sprint ? 0.62 : 0.38);
      shin.rotation.x = -knee;
      // Keep the planted sole on the pavement through the full stride.
      reach = Math.max(reach, 0.43 * Math.cos(thigh.rotation.x) + 0.417 * Math.cos(thigh.rotation.x - knee));
      foot.rotation.x = knee - thigh.rotation.x - 0.44 * flex;
      arm.rotation.x = stride * (sprint ? 1.15 : run ? 0.84 : 0.46) - (run ? 0.52 : 0.16);
      forearm.rotation.x = sprint ? 1.5 : run ? 1.18 : 0.27 + flex * 0.18;
      arm.rotation.z = s * 0.105;
      forearm.rotation.z = 0;
      cuff.visible = w.pose === "cuffed" || w.pose === "table";
      if(forearm.userData.meter)forearm.userData.meter.visible=w.pose==="radar";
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
      } else if (w.pose === "asleep") {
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
      // Talk with the right hand. Point with it when insulted.
      if (s > 0 && w.talking && !moving) {
        const seated = w.pose === "seated";
        arm.rotation.x += seated ? 0.05 : 0.25 + 0.06 * Math.sin(time * 3.1);
        forearm.rotation.x = (seated ? 1.3 : 1.15) + 0.2 * Math.sin(time * 4.7);
        forearm.rotation.z *= 0.4;
      }
      if (s > 0 && w.point > 0 && !moving) {
        const up = Math.min(1, w.point * 2);
        arm.rotation.x += (1.32 - arm.rotation.x) * up;
        forearm.rotation.x += (0.16 - forearm.rotation.x) * up;
        forearm.rotation.z *= 1 - up;
      }
    }
    if (w.point > 0) w.point -= 1 / 90;
    const seated = w.pose === "table" || w.pose === "seated";
    if (seated) {
      body.rotation.x = -0.1 - 0.22 * (w.lean ?? 0) + 0.008 * Math.sin(time * 1.7);
      head.rotation.x = -body.rotation.x * 0.5 + (w.talking ? 0.035 * Math.sin(time * 6.1) : 0);
    } else if (w.talking && !moving) head.rotation.x += 0.045 * Math.sin(time * 5.3);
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
    shade.visible = !seated && w.pose !== "asleep" && !w.lift;
    const bent = w.pose === "inspect" && (time * 0.5) % 2 > 1;
    const low = { kneel: 0.5, lift: 0.8, hurt: 0.15 }[w.pose] ?? (bent ? 0.84 : undefined);
    hip.position.y = low ?? (seated ? 0.545 : reach + 0.093 + (run ? 0.12 * Math.cos(phase) ** 2 : 0));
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
      hip.position.y = low + 0.093;
    }
    // Hands that have to end up at the head: to hold it, or a phone to the ear.
    const toHead = (limb, x, y, z) => {
      head.updateWorldMatrix(true, false);
      grab(limb, head.localToWorld(brow.set(x, y, z)));
    };
    if (w.pose === "dizzy") toHead(limbs[1], 0.08, 0.2, -0.13);
    else if (w.pose === "phone") toHead(limbs[1], 0.15, 0.11, -0.02);
    else if (w.pose === "inspect" && !bent) for (const limb of limbs) toHead(limb, limb.s * 0.12, 0.25, 0.01);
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
    mobile.visible = w.pose === "phone" || w.pose === "film";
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
    const follow = easing && dt < 0.5 ? 1 - Math.exp(-dt * 10) : 1;
    joints.forEach((j, i) => {
      if (follow < 1) j.quaternion.slerpQuaternions(shown[i], j.quaternion, follow);
      shown[i].copy(j.quaternion);
    });
    if (follow < 1) hip.position.y = height + (hip.position.y - height) * follow;
    height = hip.position.y;
    // Where somebody else can take hold of them.
    if (w.held) {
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
}
