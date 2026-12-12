import { world, region } from "./world.js";
import { snap } from "./navigation.js";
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
const jacketCloth = new T.MeshStandardMaterial({ color: jackets[0][1], roughness: 0.86 });
export const wear = (index) => jacketCloth.color.setHex(jackets[index % jackets.length][1]);

export function pedestrian(scene, outfit = "") {
  const police = outfit === "police",
    inmate = outfit === "inmate",
    clerk = outfit === "clerk",
    plain = inmate || clerk;
  const root = new T.Group();
  scene.add(root);
  const fabric = (color, roughness = 0.86) =>
    new T.MeshStandardMaterial({ color, roughness });
  const skin = fabric(0xb37651),
    hair = fabric(0x211813),
    shirt = police ? fabric(world.shirt) : inmate ? fabric(0xe8741f) : clerk ? fabric(0xe9e6df) : outfit.startsWith("passenger") ? fabric(jackets[Number(outfit.slice(-1))%jackets.length][1]) : jacketCloth,
    trim = fabric(0xffb25a),
    denim = fabric(police ? 0x131a29 : inmate ? 0xe06a18 : 0x25344b),
    black = fabric(0x171d26),
    white = fabric(0xf0ece4),
    canvas = fabric(0x3c5154);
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
    const m = part(
      parent,
      new T.CylinderGeometry(top, bottom, length, 18),
      mat,
      0,
      -length / 2,
      0,
    );
    m.scale.z = depth;
    oval(parent, mat, 0, 0, 0, top, top, top * depth);
    oval(parent, mat, 0, -length, 0, bottom, bottom, bottom * depth);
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
      region==="uk" ? fabric(world.police) : black,
      0,
      0,
      0,
    );
    vest.scale.z = 0.74;
    const belt = part(
      body,
      new T.CylinderGeometry(0.19, 0.19, 0.055, 28),
      black,
      0,
      0.045,
      0,
    );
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
  }
  const steel = new T.MeshStandardMaterial({
    color: 0xc9d0d6,
    metalness: 0.85,
    roughness: 0.28,
  });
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
  if (!police && !plain) oval(body, shirt, 0, 0.455, 0.094, 0.204, 0.093, 0.122);
  oval(body, black, 0, 0.507, 0.049, 0.151, 0.055, 0.132);
  box(body, black, 0, 0.263, -0.141, 0.013, 0.423, 0.011);
  if (police) uniform();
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
  } else if (clerk) {
    // Apron with a name tag.
    box(body, black, 0, 0.2, -0.139, 0.25, 0.36, 0.016, 0.006);
    box(body, trim, 0.06, 0.34, -0.15, 0.06, 0.024, 0.01, 0.004);
  } else {
    box(body, canvas, 0, 0.255, 0.162, 0.304, 0.352, 0.146, 0.064);
    box(body, black, 0, 0.208, 0.232, 0.264, 0.165, 0.045, 0.022);
    box(body, trim, 0, 0.224, 0.257, 0.078, 0.025, 0.006);
    for (const s of [-1, 1])
      box(body, canvas, s * 0.141, 0.333, -0.097, 0.05, 0.335, 0.059).rotation.z =
        -s * 0.09;
  }
  const head = joint(body, 0, 0.528, -0.018);
  oval(head, skin, 0, 0.027, 0, 0.072, 0.113, 0.073);
  oval(head, skin, 0, 0.146, -0.015, 0.109, 0.149, 0.116);
  oval(head, skin, 0, 0.112, -0.125, 0.019, 0.031, 0.028);
  oval(head, hair, 0, 0.194, 0.02, 0.115, 0.127, 0.116);
  oval(head, hair, 0, 0.121, 0.067, 0.099, 0.075, 0.065);
  for (const s of [-1, 1]) {
    oval(head, skin, s * 0.104, 0.124, 0.002, 0.021, 0.033, 0.022);
    oval(head, hair, s * 0.044, 0.151, -0.118, 0.012, 0.009, 0.008);
    box(head, hair, s * 0.044, 0.17, -0.119, 0.046, 0.009, 0.008);
  }
  oval(head, hair, 0, 0.067, -0.114, 0.029, 0.004, 0.006);
  if (plain) oval(head, hair, 0, 0.222, 0.004, 0.113, 0.078, 0.118);
  else {
    oval(head, denim, 0, 0.234, 0.008, 0.123, 0.099, 0.136);
    oval(head, denim, 0, 0.203, -0.117, 0.117, 0.011, 0.101);
  }
  if (police) box(head, trim, 0, 0.246, -0.124, 0.034, 0.034, 0.012, 0.006);
  const limbs = [];
  for (const s of [-1, 1]) {
    const thigh = joint(hip, s * 0.094, 0, 0);
    limb(thigh, denim, 0.43, 0.096, 0.073, 1.14);
    const shin = joint(thigh, 0, -0.43, 0);
    limb(shin, denim, 0.417, 0.074, 0.054, 1.06);
    const foot = joint(shin, 0, -0.417, 0);
    box(foot, black, 0, -0.013, -0.038, 0.137, 0.13, 0.259, 0.058);
    box(foot, white, 0, -0.077, -0.043, 0.145, 0.042, 0.274, 0.017);
    for (let j = 0; j < 3; j++)
      box(
        foot,
        white,
        0,
        0.037 - j * 0.008,
        -0.058 - j * 0.023,
        0.094,
        0.01,
        0.012,
      );
    const arm = joint(body, s * 0.218, 0.422, 0);
    limb(arm, shirt, 0.292, 0.086, 0.062);
    arm.rotation.z = s * 0.105;
    const forearm = joint(arm, 0, -0.292, 0);
    limb(forearm, shirt, 0.235, 0.065, 0.048);
    part(
      forearm,
      new T.CylinderGeometry(0.051, 0.049, 0.058, 16),
      black,
      0,
      -0.23,
      0,
    );
    oval(forearm, skin, 0, -0.313, -0.007, 0.044, 0.084, 0.052);
    oval(forearm, skin, -s * 0.026, -0.303, -0.048, 0.022, 0.043, 0.019);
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
  return (w, show, time) => {
    root.visible = !!w && show;
    if (!root.visible) return;
    const moving = !!w.remaining,
      run = moving && w.run,
      sprint = run && w.sprint;
    const phase = (w.steps + w.progress) * Math.PI;
    const curb =
      w.x < -9 || w.x < 720 &&
      Math.min(Math.abs(w.x - snap(w.x)), Math.abs(w.z - snap(w.z))) > 9;
    root.position.set(w.x, curb ? 0.12 : 0.01, w.z);
    root.rotation.set(0, w.yaw + (moving ? w.offset : 0), 0);
    if (w.pose === "asleep") {
      // Flat on the back, with the head where the pillow is.
      root.position.set(w.bed.x, w.bed.y, w.bed.z);
      root.rotation.set(Math.PI / 2, w.bed.yaw, 0, "YXZ");
    }
    let reach = 0;
    body.rotation.x = sprint
      ? -0.36
      : run
      ? -0.21
      : moving
        ? -0.068
        : -0.016 + 0.009 * Math.sin(time * 2);
    body.rotation.y = moving ? 0.115 * Math.cos(phase) : 0;
    head.rotation.x = -body.rotation.x * 0.67;
    for (const { s, thigh, shin, foot, arm, forearm, cuff } of limbs) {
      const stride = moving ? s * Math.cos(phase) : 0;
      const flex = moving ? Math.max(0, s * Math.sin(phase)) : 0;
      const knee = 0.095 + flex * (sprint ? 1.72 : run ? 1.34 : 0.78);
      thigh.rotation.x = 0.05 - stride * (sprint ? 0.95 : run ? 0.69 : 0.425) + flex * (sprint ? 0.62 : 0.38);
      shin.rotation.x = -knee;
      // Keep the planted sole on the pavement through the full stride.
      reach = Math.max(
        reach,
        0.43 * Math.cos(thigh.rotation.x) +
          0.417 * Math.cos(thigh.rotation.x - knee),
      );
      foot.rotation.x = knee - thigh.rotation.x - 0.44 * flex;
      arm.rotation.x = stride * (sprint ? 1.15 : run ? 0.84 : 0.46) - (run ? 0.52 : 0.16);
      forearm.rotation.x = sprint ? 1.5 : run ? 1.18 : 0.27 + flex * 0.18;
      arm.rotation.z = s * 0.105;
      forearm.rotation.z = 0;
      cuff.visible = w.pose === "cuffed" || w.pose === "table";
      if (w.pose === "cuffed") {
        // Wrists together behind the back.
        arm.rotation.set(-0.6 - stride * 0.04, 0, s * 0.02);
        forearm.rotation.set(-0.16, 0, -s * 0.74);
      } else if (w.pose === "cuffing") {
        // Both hands on the wrists of the person in front.
        arm.rotation.set(0.5, 0, -s * 0.06);
        forearm.rotation.set(0.62, 0, -s * 0.3);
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
    shade.visible = !seated && w.pose !== "asleep";
    hip.position.y = seated
      ? 0.545
      : reach + 0.093 + (run ? 0.12 * Math.cos(phase) ** 2 : 0);
  };
}
