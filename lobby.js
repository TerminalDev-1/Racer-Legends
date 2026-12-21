import * as T from "three";
import { forge } from "./car.js";
import { modelOf } from "./models.js";
import { pedestrian } from "./pedestrian.js";
import { patrolcar } from "./patrolcar.js";
import { blockOf } from "./districts.js";

// The picture behind the start menu: the real city, with whoever you are about
// to be standing next to their car. Every life has its own corner of town, its
// own time of day and its own weather. main.js lends us the camera and the sky
// while the menu is open, and gets both back untouched.
const from = (kind, u, v) => {
  const b = blockOf(kind);
  return { x: b.x + u, z: b.z + v };
};
// `eye` is where the camera stands and `yaw` where it looks. `turn` is how far
// somebody is turned away from the camera. The person and the car stand in
// whatever room the sign leaves; the rest is placed in metres right and ahead.
const sets = {
  civilian: {
    eye: from("fair", -64, -36), yaw: -2.2, hour: 17.1, sky: "Sunny",
    person: { turn: -0.35, pose: "waiting" },
    car: { turn: 0.75 },
  },
  criminal: {
    eye: from("docks", 14, 24), yaw: 0.35, hour: 22.6, sky: "Rain",
    person: { turn: 0.4 },
    car: { turn: -0.7 },
    light: [0xffd9a0, 75],
  },
  police: {
    eye: from("police", -40, 38), yaw: -0.5, hour: 15.4, sky: "Sunny",
    person: { turn: -0.2 },
    car: { turn: 0.7 },
    lights: true,
  },
  anthropic: {
    eye: from("bus", 40, 4), yaw: 1.45, hour: 13, sky: "Cloudy",
    person: { turn: 0.3, pose: "phone" },
    car: { turn: -0.7 },
  },
  chase: {
    eye: from("stadium", 58, 30), yaw: 0.12, hour: 20.4, sky: "Storm",
    person: { turn: 0.5 },
    car: { turn: -0.35 },
    chasers: [{ share: 0.42, ahead: 17, turn: 0.12 }, { share: 0.93, ahead: 21, turn: -0.1 }],
    light: [0xdfe8ff, 60],
  },
};
const SKIES = {
  Sunny: { rain: 0, storm: 0, fog: 0, cover: 0.21 },
  Cloudy: { rain: 0, storm: 0, fog: 0, cover: 0.68 },
  Rain: { rain: 1, storm: 0, fog: 0, cover: 0.95 },
  Storm: { rain: 1, storm: 1, fog: 0, cover: 0.95 },
};
const LENS = 34;

// `lamp` is the headlight of the player's car, which has nothing to do while the
// menu is up. A light of our own would have every shader compiled again.
export function lobby(scene, { climate }, lamp, blue) {
  const built = {},
    cars = new Map(),
    cruisers = [],
    glow = new T.Color(0xffefca);
  let on = "",
    before = null, // the sky as the game left it
    time = 0;
  const park = (id, paint) => {
    if (!cars.has(id)) {
      const rig = forge(id),
        root = new T.Group();
      root.add(rig.root);
      root.visible = false;
      scene.add(root);
      cars.set(id, { rig, root });
    }
    const car = cars.get(id);
    if (paint !== undefined) car.rig.paint.color.setHex(paint);
    return car;
  };
  const cruiser = (i) => {
    if (cruisers[i]) return cruisers[i];
    const rig = forge(patrolcar.id),
      root = new T.Group();
    root.add(rig.root);
    root.visible = false;
    scene.add(root);
    return (cruisers[i] = { rig, root });
  };
  // From metres right and ahead of the camera to a place in the city.
  const place = (set, { right, ahead }) => ({
    x: set.eye.x - ahead * Math.sin(set.yaw) + right * Math.cos(set.yaw),
    z: set.eye.z - ahead * Math.cos(set.yaw) - right * Math.sin(set.yaw),
  });
  const stand = (root, set, spot, right = spot.right, ahead = spot.ahead) => {
    const { x, z } = place(set, { right, ahead });
    root.position.set(x, 0, z);
    root.rotation.y = set.yaw + Math.PI + spot.turn;
  };
  function clear() {
    for (const { root } of [...cars.values(), ...cruisers]) root.visible = false;
    for (const draw of Object.values(built)) draw(null, true, time);
  }
  return {
    get on() {
      return on;
    },
    sets,
    // Everything that takes a moment to build, before anybody is looking.
    prepare(list) {
      for (const { id, car } of list) {
        built[id] ??= pedestrian(scene, id === "police" ? "officer" : id === "chase" ? "civilian" : id, { keen: 0 });
        park(car);
      }
    },
    show(id, car, paint) {
      clear();
      const set = sets[id];
      on = id;
      before ??= { ...climate };
      Object.assign(climate, SKIES[set.sky], { hour: set.hour, flash: 0, weatherTime: 0 });
      climate.set(set.sky);
      this.car = park(car, paint);
      this.car.root.visible = true;
      set.chasers?.forEach((_, i) => (cruiser(i).root.visible = true));
    },
    hide() {
      if (!on) return;
      clear();
      on = "";
      lamp.color.copy(glow);
      lamp.intensity = 0;
      blue.set(0, 0, 0, 0);
      if (before) Object.assign(climate, before);
      before = null;
    },
    // `taken` is the share of the window, from the left, that the sign covers.
    shot(cam, dt, taken = 0) {
      if (!on) return;
      time += dt;
      const set = sets[on],
        wide = Math.tan(T.MathUtils.degToRad(LENS / 2)) * cam.aspect, // half the view, a metre away
        // Far enough back for a whole car to fit next to the sign.
        far = T.MathUtils.clamp(4.9 / (2 * wide * (1 - taken)), 8.2, 13),
        near = far * 0.56,
        at = (share, ahead) => (2 * (taken + (1 - taken) * share) - 1) * wide * ahead,
        sway = Math.sin(time * 0.22) * 0.16;
      const { person } = set,
        { x, z } = place(set, { right: at(0.27, near), ahead: near });
      for (const [id, draw] of Object.entries(built))
        draw(id === on ? { x, z, yaw: set.yaw + Math.PI + person.turn, steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0, pose: person.pose ?? "" } : null, true, time);
      stand(this.car.root, set, set.car, at(0.64, far), far);
      this.car.rig.beacons?.(!!set.lights, time);
      set.chasers?.forEach((spot, i) => {
        stand(cruisers[i].root, set, spot, at(spot.share, spot.ahead), spot.ahead);
        cruisers[i].rig.beacons(true, time + i * 0.37);
      });
      // Blue light on the wet road, and a street lamp over the camera's shoulder.
      const { x: u, z: v } = place(set, { right: at(0.5, 15), ahead: 15 });
      blue.set(u, v, time, set.chasers ? 0.8 : 0);
      const [color, power] = set.light ?? [0xffffff, 0],
        from = place(set, { right: at(0.05, near), ahead: 0.4 }),
        to = place(set, { right: at(0.45, near), ahead: near + 1 });
      lamp.color.setHex(color);
      lamp.intensity = power;
      lamp.position.set(from.x, 3.6, from.z);
      lamp.target.position.set(to.x, 0.9, to.z);
      cam.position.set(set.eye.x + sway * Math.cos(set.yaw), 1.42 + Math.sin(time * 0.17) * 0.05, set.eye.z - sway * Math.sin(set.yaw));
      cam.rotation.set(-0.035, set.yaw + sway * 0.05, 0, "YXZ");
      cam.fov = LENS;
    },
  };
}
