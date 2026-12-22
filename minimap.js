import * as T from "three";
import { grids } from "./navigation.js";
import { links } from "./network.js";
import { circuit, estate } from "./districts.js";
import { bridges, EAST, NORTH, SOUTH, WEST } from "./river.js";

// The map on an officer's dashboard: the city in three dimensions, turned the
// way the car is heading, with an arrow over everybody worth a visit. Drawn by
// the game's own renderer into a panel of the page.
export const AMBER = 0xffa51f,
  RED = 0xff3347;

// An arrow that points straight down, with its tip in the middle of nowhere.
export function arrow() {
  const shape = new T.Shape();
  for (const [x, y] of [[0, 0], [0.62, 0.72], [0.25, 0.72], [0.25, 1.5], [-0.25, 1.5], [-0.25, 0.72], [-0.62, 0.72]]) shape[x || y ? "lineTo" : "moveTo"](x, y);
  return new T.ExtrudeGeometry(shape, { depth: 0.26, bevelEnabled: true, bevelSize: 0.05, bevelThickness: 0.05, bevelSegments: 2 }).translate(0, 0, -0.13);
}
// A flat pointer for cars, nose towards -z.
function pointer() {
  const shape = new T.Shape();
  for (const [i, [x, y]] of [[0, 1], [0.72, -0.8], [0, -0.42], [-0.72, -0.8]].entries()) shape[i ? "lineTo" : "moveTo"](x, y);
  return new T.ExtrudeGeometry(shape, { depth: 0.3, bevelEnabled: true, bevelSize: 0.06, bevelThickness: 0.08, bevelSegments: 2 }).rotateX(-Math.PI / 2);
}
export function minimap(renderer, town, panel) {
  const scene = new T.Scene(),
    cam = new T.PerspectiveCamera(38, 1.3, 5, 900),
    flat = (color) => new T.MeshBasicMaterial({ color });
  scene.background = new T.Color(0xdbe3e8);
  scene.fog = new T.Fog(0xdbe3e8, 330, 560);
  scene.add(new T.HemisphereLight(0xffffff, 0x8b9aa6, 2.2));
  const sun = new T.DirectionalLight(0xffffff, 2.3);
  sun.position.set(-0.5, 1, 0.35);
  scene.add(sun);

  // ---- The city, once ----------------------------------------------------------
  const sheets = new Map();
  const sheet = (color, y, x, z, w, l) => {
    if (!sheets.has(color)) sheets.set(color, []);
    sheets.get(color).push([x, y, z, w, l]);
  };
  const ROAD = 0xffffff,
    WATER = 0x79bdea,
    LAND = 0xbfcbd2;
  for (const { west, east, north, south } of grids) {
    sheet(LAND, -0.6, (west + east) / 2, (north + south) / 2, east - west + 26, south - north + 26);
    for (let x = west; x <= east; x += 120) sheet(ROAD, 0, x, (north + south) / 2, 16, south - north + 16);
    for (let z = north; z <= south; z += 120) sheet(ROAD, 0, (west + east) / 2, z, east - west + 16, 16);
  }
  sheet(WATER, -0.4, (EAST + WEST) / 2, (NORTH + SOUTH) / 2, EAST - WEST, SOUTH - NORTH);
  for (const b of bridges) sheet(ROAD, 0.4, -120, b.z, 226, 16);
  const plane = new T.PlaneGeometry(1, 1).rotateX(-Math.PI / 2),
    place = new T.Object3D();
  const batch = (geometry, material, list, set) => {
    const mesh = new T.InstancedMesh(geometry, material, list.length);
    mesh.frustumCulled = false;
    list.forEach((item, i) => {
      set(item);
      place.updateMatrix();
      mesh.setMatrixAt(i, place.matrix);
    });
    scene.add(mesh);
    return mesh;
  };
  for (const [color, list] of sheets)
    batch(plane, flat(color), list, ([x, y, z, w, l]) => {
      place.position.set(x, y, z);
      place.scale.set(w, 1, l);
    });
  // Motorways are lines through the country, and so is the race circuit.
  const loop = Array.from({ length: Math.ceil(circuit.length / 14) + 1 }, (_, i) => circuit.at(i * 14));
  sheet(LAND, -0.6, (estate.west + estate.east) / 2, (estate.north + estate.south) / 2, estate.east - estate.west, estate.south - estate.north);
  for (const { nodes, width } of [...links, { nodes: loop, width: 9 }]) {
    const at = [],
      index = [];
    nodes.forEach(({ x, z }, i) => {
      const a = nodes[Math.max(0, i - 1)],
        b = nodes[Math.min(nodes.length - 1, i + 1)],
        n = Math.hypot(b.x - a.x, b.z - a.z) || 1,
        u = ((b.z - a.z) / n) * width,
        v = ((b.x - a.x) / n) * width;
      at.push(x + u, 0.1, z - v, x - u, 0.1, z + v);
      if (i) index.push(2 * i - 2, 2 * i - 1, 2 * i, 2 * i, 2 * i - 1, 2 * i + 1);
    });
    const strip = new T.BufferGeometry().setAttribute("position", new T.Float32BufferAttribute(at, 3)).setIndex(index);
    const mesh = new T.Mesh(strip, new T.MeshBasicMaterial({ color: ROAD, side: T.DoubleSide }));
    mesh.frustumCulled = false;
    scene.add(mesh);
  }
  const blocks = town.buildings.filter((b) => b.w > 3 && b.l > 3 && b.w < 60 && b.l < 60);
  batch(new T.BoxGeometry(2, 1, 2).translate(0, 0.5, 0), new T.MeshLambertMaterial({ color: 0xe3e9ec }), blocks, (b) => {
    // The footprints are real. The heights only have to look like a city.
    const tall = 5 + ((Math.abs(Math.round(b.x * 7 + b.z * 13)) * 37) % 11);
    place.position.set(b.x, 0, b.z);
    place.scale.set(b.w, tall, b.l);
  });

  // ---- Whoever is on it ----------------------------------------------------------
  const down = arrow(),
    nose = pointer(),
    me = new T.Mesh(nose, new T.MeshLambertMaterial({ color: 0x2f7dff, emissive: 0x0d49b8 }));
  me.scale.setScalar(11);
  scene.add(me);
  const marks = [0, 1, 2, 3].map(() => {
    const material = new T.MeshLambertMaterial(),
      pin = new T.Mesh(down, material),
      car = new T.Mesh(nose, material),
      label = document.createElement("span");
    car.scale.setScalar(8);
    scene.add(pin, car);
    panel.append(label);
    return { pin, car, label, material };
  });

  // ---- Onto the page -----------------------------------------------------------------
  const picture = new T.WebGLRenderTarget(8, 8, { type: T.HalfFloatType, samples: 4 });
  const glass = new T.ShaderMaterial({
    uniforms: { map: { value: picture.texture }, size: { value: new T.Vector2(1, 1) }, round: { value: 10 }, alarm: { value: 0 } },
    transparent: true,
    depthTest: false,
    depthWrite: false,
    vertexShader: "varying vec2 st;void main(){st=position.xy*.5+.5;gl_Position=vec4(position,1.);}",
    fragmentShader: `
      varying vec2 st;uniform sampler2D map;uniform vec2 size;uniform float round,alarm;
      void main(){
        vec2 p=abs(st-.5)*size-size*.5+round;
        float edge=length(max(p,0.))+min(max(p.x,p.y),0.)-round;
        vec3 col=texture2D(map,st).rgb;
        // With the siren on, its edge flashes red and blue.
        vec3 rim=st.x<.5?vec3(1.,.08,.12):vec3(.1,.35,1.);
        col=mix(col,rim,smoothstep(-5.,-3.6,edge)*alarm);
        // A little under the frame, so there is no gap in the corners.
        gl_FragColor=vec4(col,1.-smoothstep(1.,2.,edge));
        #include <colorspace_fragment>
      }`,
  });
  const sheetOf = new T.Mesh(new T.BufferGeometry().setAttribute("position", new T.Float32BufferAttribute([-1, -1, 0, 3, -1, 0, -1, 3, 0], 3)), glass);
  sheetOf.frustumCulled = false;
  const front = new T.Scene().add(sheetOf),
    still = new T.Camera(),
    shown = new T.Vector3();
  let turn = null;
  return {
    // `who` is {x, z, yaw}. `list` holds {x, z, yaw, color, text, on}.
    draw(who, list, time, alarm = 0) {
      const box = panel.getBoundingClientRect();
      if (!box.width) return;
      const gap = turn === null ? 0 : Math.atan2(Math.sin(who.yaw - turn), Math.cos(who.yaw - turn));
      turn = turn === null ? who.yaw : turn + gap * 0.12;
      const sin = Math.sin(turn),
        cos = Math.cos(turn);
      // A bit behind and well above, looking over the car at what is coming.
      cam.position.set(who.x + 168 * sin, 252, who.z + 168 * cos);
      cam.lookAt(who.x - 6 * sin, 0, who.z - 6 * cos);
      cam.aspect = box.width / box.height;
      cam.updateProjectionMatrix();
      cam.updateMatrixWorld();
      cam.matrixWorldInverse.copy(cam.matrixWorld).invert();
      me.position.set(who.x, 3, who.z);
      me.rotation.y = who.yaw;
      marks.forEach(({ pin, car, label, material }, i) => {
        const c = list[i];
        pin.visible = car.visible = !!c;
        label.hidden = !c;
        if (!c) return;
        const dx = c.x - who.x,
          dz = c.z - who.z;
        // Off the map, the arrow waits at its edge and points the way.
        const fits = (k) => {
          shown.set(who.x + dx * k, 20, who.z + dz * k).applyMatrix4(cam.matrixWorldInverse);
          if (shown.z > -20) return false;
          shown.applyMatrix4(cam.projectionMatrix);
          return Math.abs(shown.x) < 0.84 && shown.y < 0.7 && shown.y > -0.74;
        };
        let k = 1;
        if (!fits(1)) {
          let lo = 0;
          for (let n = 0; n < 12; n++) fits((lo + k) / 2) ? (lo = (lo + k) / 2) : (k = (lo + k) / 2);
          k = lo;
        }
        const off = k < 1,
          x = who.x + dx * k,
          z = who.z + dz * k;
        // Any brighter and the amber bleaches to yellow on the white map.
        material.color.setHex(c.color).multiplyScalar(0.55);
        material.emissive.setHex(c.color).multiplyScalar(c.on ? 0.34 : 0.22);
        const size = c.on ? 25 : 19;
        pin.scale.setScalar(size);
        if (off) {
          // Flat on the ground, tip outwards.
          const out = Math.atan2(dx, dz);
          pin.rotation.set(-Math.PI / 2, 0, 0);
          pin.rotation.order = "YXZ";
          pin.rotation.y = out;
          pin.rotation.x = -Math.PI / 2;
          pin.position.set(x, 26, z);
        } else {
          pin.rotation.order = "XYZ";
          pin.rotation.set(0, turn, 0);
          pin.position.set(x, 8 + (c.on ? 3.5 * Math.abs(Math.sin(time * 3.2)) : 0), z);
        }
        car.visible = !off;
        car.position.set(x, 2, z);
        car.rotation.y = c.yaw;
        shown.set(x, off ? 26 : 8 + size * 1.75, z).project(cam);
        if (label.textContent !== c.text) label.textContent = c.text;
        label.className = c.on ? "on" : "";
        label.style.setProperty("--tone", "#" + new T.Color(c.color).getHexString());
        label.style.left = Math.max(12, Math.min(88, 50 + shown.x * 50)) + "%";
        // A flat map has less room above its first name.
        label.style.top = Math.max(2600 / box.height, Math.min(90, 50 - shown.y * 50 + (off ? (shown.y < -0.3 ? -9 : 17) : 0))) + "%";
      });
      // Two names on one spot: the target keeps its name, or else the first. At
      // the edge of the map an arrow without a name says nothing, so it goes too.
      const named = marks.filter(({ label }) => !label.hidden),
        kept = [];
      named.sort((a, b) => (b.label.className === "on") - (a.label.className === "on"));
      for (const { mark, r } of named.map((mark) => ({ mark, r: mark.label.getBoundingClientRect() }))) {
        const far = !mark.car.visible,
          room = far ? 30 : 2,
          free = kept.every((o) => r.right < o.left || r.left > o.right || r.bottom + room < o.top || r.top - room > o.bottom);
        mark.label.style.opacity = free ? 1 : 0;
        if (free) kept.push(r);
        else if (far) mark.pin.visible = false;
      }
      const canvas = renderer.domElement.getBoundingClientRect(),
        ratio = renderer.domElement.width / canvas.width,
        w = Math.round(box.width * ratio),
        h = Math.round(box.height * ratio);
      if (picture.width !== w || picture.height !== h) picture.setSize(w, h);
      const { autoClear, toneMapping } = renderer,
        shadows = renderer.shadowMap.autoUpdate;
      renderer.toneMapping = T.NoToneMapping;
      renderer.shadowMap.autoUpdate = false;
      renderer.setRenderTarget(picture);
      renderer.autoClear = true;
      renderer.render(scene, cam);
      renderer.setRenderTarget(null);
      renderer.autoClear = false;
      glass.uniforms.size.value.set(box.width, box.height);
      glass.uniforms.alarm.value = alarm;
      const size = renderer.getSize(new T.Vector2()),
        unit = size.x / canvas.width;
      renderer.setViewport((box.left - canvas.left) * unit, (canvas.bottom - box.bottom) * unit, box.width * unit, box.height * unit);
      renderer.render(front, still);
      renderer.setViewport(0, 0, size.x, size.y);
      Object.assign(renderer, { autoClear, toneMapping });
      renderer.shadowMap.autoUpdate = shadows;
    },
  };
}
