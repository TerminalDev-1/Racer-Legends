import { accident, contact, pose, rebound, slide, velocity } from "./collisions.js";
import { Damage, bend, dentOn } from "./damage.js";
import { aftermath } from "./wreck.js";
import { gap } from "./detour.js";
import { knock } from "./traffic.js";
import {aisle, entrance, gate, desk} from "./travel.js";
import { MovementKeys, isMovementKey } from "./movement.js";
import { laneSign, region, world } from "./world.js";
import { cityLife } from "./life.js";
import { cinema } from "./cinema.js";
import { pedestrian } from "./pedestrian.js";
import { ready, watch } from "./people.js";
import { precompile } from "./warmup.js";
import { footpath, followFootpath } from "./footpath.js";
import { atmosphere, climates } from "./weather.js";
import { lives, menu, skipMenu } from "./menu.js";
import { lobby } from "./lobby.js";
import { chart } from "./chart.js";
import { crowd } from "./crowd.js";
import { sunlight } from "./sunlight.js";
import { skylight } from "./environment.js";
import { clouds } from "./clouds.js";
import { Lightning, bolts, weatherSound } from "./storm.js";
import { gale } from "./greenery.js";
import { engine } from "./engine.js";
import { asphalt } from "./effects.js";
import * as T from "three";
import { RoomEnvironment } from "three/addons/environments/RoomEnvironment.js";
import { makeCar } from "./car.js";
import { modelOf } from "./models.js";
import { city } from "./city.js";
import { Conversation, nearby, describe } from "./directions.js";
import { road, autopilot, route, angle, places, distance } from "./navigation.js";
import { phone } from "./phone.js";
import { relative } from "./patrol.js";
import { Gears } from "./gears.js";
import { activities } from "./activities.js";
document.body.dataset.region = region;
document.body.dataset.life = mode;
document.body.classList.toggle("round-signs", region!=="us");
const renderer = new T.WebGLRenderer({ antialias: false });
renderer.toneMapping = T.ACESFilmicToneMapping;
renderer.toneMappingExposure = 1.12;
document.body.prepend(renderer.domElement);
const scene = new T.Scene(),
  cam = new T.PerspectiveCamera(54, 1, 0.09, 1500);
// Every pass asks where everything is, and most of the city is hidden at any
// time. What is out of sight is worked out again when it comes back.
const place = scene.updateMatrixWorld;
scene.updateMatrixWorld = function (force) {
  const all = this.children;
  this.children = all.filter((o) => o.visible || !o.matrixAutoUpdate);
  try {
    place.call(this, force);
  } finally {
    this.children = all;
  }
};
function resize() {
  renderer.setPixelRatio(
    Math.min(
      devicePixelRatio,
      1.5,
      Math.sqrt(2304000 / (innerWidth * innerHeight)),
    ),
  );
  renderer.setSize(innerWidth, innerHeight);
  cam.aspect = innerWidth / innerHeight;
  cam.updateProjectionMatrix();
}
onresize = resize;
resize();
fit();
scene.fog = new T.FogExp2(0xffbc97, 0.0057);
const ambient = new T.HemisphereLight(0xd5e7ff, 0xc29d85, 1.05);
scene.add(ambient);
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = T.PCFShadowMap;
const daylight = sunlight(scene),
  { sun } = daylight;
const sky = atmosphere(scene, sun, ambient, daylight.follow);
sky.climate.set(world.sky);
const paintClouds = clouds(renderer, sky.uniforms);
const relight = skylight(renderer, scene, sky.uniforms, sky.material);
const ride = makeCar(scene),
  { car, roll } = ride;
const pavement = asphalt();
const town = city(scene, pavement, sky.uniforms.phase, sky.uniforms.sunDir, sky.uniforms.time);
const people = crowd(scene);
// Anthropic mode: a speech bubble over everybody close by.
const roastTags = anthropic ? placards(people.cast, cam, renderer.domElement) : null;
watch(cam);
const avatar = pedestrian(scene);
let footThird = true;
const vehicle = { x: 120 + laneSign * 2.2, z: 60, yaw: 0 };
let nav,
  steer = 0,
  reverse = false;

import { cockpit } from "./cabin.js";
import { ocean } from "./water.js";
import { Walker } from "./explore.js";
import { KM, MAX_SPEED, stepVoice } from "./commands.js";
import { HOME, nearestShop } from "./career.js";
import { anthropic, criminal, mode, onDuty, cityChase, save } from "./mode.js";
import { placards } from "./placards.js";
import { bend as curl, guard } from "./clearway.js";
import { Voyage } from "./voyage.js";
import { fit } from "./fit.js";
import { fleet } from "./fleet.js";
import { WATER, bridges, slipAt, slips } from "./river.js";
import { voices } from "./voices.js";
import { microphone } from "./microphone.js";
const cabin = cockpit(scene),
  water = ocean(scene);
const boats = fleet(scene, water);
const renderFrame = cinema(renderer, scene, cam, town.street, cabin, car, sky, water);
const lamp = new T.SpotLight(0xffefca, 0, 65, 0.56, 0.62, 1.2);
scene.add(lamp, lamp.target);
const $ = (id) => document.getElementById(id);
for (const el of document.querySelectorAll(".money")) el.textContent=world.money;
if(region==="uk") $("officerName").textContent="PC Reyes";
let speed = 0,
  order,
  walker,
  paused = false,
  exit = false,
  pending,
  third = true,
  look = 0,
  chase = 0,
  pitch = 0,
  last = 0,
  lightsOn = null,
  muted = false,
  ctx,
  motor,
  weather;
const facing = new T.Vector3();
const keys = new MovementKeys();
const gears = new Gears();
// The trip stays on the dash for a moment after the driver takes over, and
// for as long as the police are involved.
let lastTrip = "",
  tripAge = 0,
  custodyCam = null,
  custodyTime = 0,
  custodyCut = "";
let recovery = 0,
  impactTimer = 0;
// ---- Crashes ----------------------------------------------------------------
// Dents, marks on the road and whatever the crash knocked loose.
let savedDents;
try {
  savedDents = save;
} catch {}
const damage = new Damage(savedDents),
  scars = aftermath(scene);
let motion = null, // sliding after a hit, until the tyres grip again
  smoking = 0,
  repairing = 0;
// The car in use: its body, how it drives and the dents it already had.
let chaseStage = null;
let model = modelOf("legend");
function drive(id, color) {
  model = modelOf(id);
  ride.set(id, color);
  cabin.fit(ride.rig.bonnet, 1.12 + model.eye);
  damage.soft = model.soft;
  damage.load("pacific-damage-v1" + (id === "legend" ? "" : "-" + id));
  showDamage();
}
function showDamage() {
  const { bend: bodywork, beams, glow, hazards } = ride.rig;
  bodywork(damage.dents);
  // A lamp goes out when the corner it sits in is crushed.
  lampsLeft = 2;
  for (const [i, side] of [-1, 1].entries()) {
    const gone = damage.dents.some((d) => d.power > 0.2 && Math.hypot(d.x - side * 0.64, d.z + 2.3) < 0.6 + 0.6 * d.power);
    beams[i].color.copy(gone ? new T.Color(0.03, 0.03, 0.035) : glow);
    if (gone) lampsLeft--;
  }
  // Indicators move with the metal they sit in, or break with it.
  for (const lamp of hazards.children) {
    const { x, z, y } = (lamp.userData.home ??= lamp.position.clone());
    const p = bend({ x, y, z }, damage.dents);
    lamp.position.set(p.x, p.y, p.z);
    lamp.visible = Math.hypot(p.x - x, p.z - z) < 0.12;
  }
  const { zones, condition } = damage;
  $("wear").hidden = condition === 100;
  $("wear").setAttribute("aria-label", "Car condition " + condition + "%");
  $("wear").querySelector("b").textContent = condition + "%";
  for (const path of $("wear").querySelectorAll("path")) {
    const bad = zones[path.dataset.zone];
    path.style.fill = bad > 0.015 ? `hsl(${Math.round(48 - 48 * bad)} 100% 54%)` : "";
  }
}
let lampsLeft = 2;
// Slipways are part of the road, down to where the tyres let go.
const drivable = (x, z) => road(x, z) || !!slipAt(x, z, 1);
// ---- Into the river -----------------------------------------------------------
const sea = new Voyage((name, data) => {
  const { sound } = life.force;
  if (name === "glide") {
    interrupt();
    conversation.clear();
    gears.clear();
    speed = 0;
    motion = null;
    reverse = false;
    look = pitch = 0;
    if (!$("phone").hidden) gps.show(false);
    document.body.classList.add("film");
  } else if (name === "rail") {
    const { hit, normal } = data,
      out = { x: -normal.x, z: -normal.z };
    town.quay.smash(hit);
    damage.hit(vehicle, { at: { x: vehicle.x - out.x * 2.3, z: vehicle.z - out.z * 2.3 }, normal: out }, 4.5);
    showDamage();
    scars.burst({ at: hit, normal: out }, 17, [0x2f4a44, 0x9aa5a4, car.userData.paint]);
    shake = 0.9;
    if (!muted) sound?.crash(0.9);
    life.breakout();
  } else if (name === "splash" || name === "breach") {
    boats.splash(data);
    shake = 0.8;
    if (!muted) sound?.splash(data.power);
    if (name === "splash" && !muted) sound?.under(6);
  } else if (name === "unfold") {
    if (!muted) sound?.unfold();
  } else if (name === "boat") {
    document.body.classList.remove("film");
    keys.clear();
    look = pitch = 0;
    keyTips("boat");
    say("It floats · Slipways take you back ashore");
  } else if (name === "float") {
    speed = 0;
    order = nav = null;
    life.police.afloat = true;
    boats.splash({ x: vehicle.x, z: vehicle.z, power: 0.3 });
    if (!muted) {
      sound?.splash(0.35);
      sound?.unfold();
    }
    keyTips("boat");
    say("Boat mode · Slipways take you back ashore");
  } else if (name === "land") {
    speed = data.speed * 3.6;
    reverse = false;
    gears.clear();
    if (!muted) sound?.unfold();
    keyTips(false);
    say("Tyres on the ground");
    wetTyres = true;
  } else if (name === "hit" && data.closing > 1.5) {
    shake = Math.max(shake, Math.min(0.8, data.closing / 12));
    if (data.closing > 4) {
      damage.hit(vehicle, data, data.closing * 0.45);
      showDamage();
      if (!muted) sound?.crash(Math.min(0.8, data.closing / 14));
    } else if (!muted) sound?.scrape();
  }
});
let wetTyres = false; // came out of the river and has not reached the street yet
// Faster cars make faster boats, between about 50 and 70 mph.
const knots = () => (38 + model.top * 0.11) * 0.44704;
// One frame on the water. Voice orders work like on the road.
function boating(dt, controls) {
  let { move, turn } = controls;
  if (sea.film) {
    sea.update(dt, vehicle, controls, {});
    boats.at({ x: vehicle.x, y: sea.y, z: vehicle.z });
    return "";
  }
  if (move || turn) order = null;
  else if (order) {
    const now = sea.speed / 0.44704,
      stopping = order.mode === "Stop";
    if (order.mode === "Hold") order.mph ??= now;
    move = stopping ? (now > 1.5 ? -1 : 0) : now < (order.mph ?? 400) ? 1 : 0;
    if (stopping && !move) order = null;
  }
  sea.clock = water.clock.value - dt;
  sea.update(dt, vehicle, { move, turn }, { top: knots() * (life.marine.hull ? 1 : 0.06), go: model.go, grip: Math.min(1.3, model.grip) }, water.rough.value);
  steer += (turn - steer) * (1 - Math.exp(-9 * dt));
  if (sea.boat) speed = sea.speed * 3.6;
  return move > 0 ? "Full ahead" : move < 0 ? "Astern" : sea.speed > 1 ? "Drifting" : "Afloat";
}
// Which way the kerb pushes back: towards wherever there still is road.
function kerb({ x, z, yaw }) {
  let nx = 0,
    nz = 0;
  for (let i = 0; i < 24; i++) {
    const a = (i * Math.PI) / 12;
    if (!drivable(x + Math.cos(a) * 0.9, z + Math.sin(a) * 0.9)) continue;
    nx += Math.cos(a);
    nz += Math.sin(a);
  }
  const l = Math.hypot(nx, nz) || 1,
    normal = { x: nx / l, z: nz / l };
  // The corner that reaches furthest over the edge.
  const c = Math.cos(yaw),
    s = Math.sin(yaw);
  const corners = [-1, 1].flatMap((r) => [-1, 1].map((b) => ({ x: x + r * 1.05 * c + b * 2.35 * s, z: z - r * 1.05 * s + b * 2.35 * c })));
  const depth = (p) => -(p.x - x) * normal.x - (p.z - z) * normal.z;
  const most = Math.max(...corners.map(depth)),
    touching = corners.filter((p) => depth(p) > most - 0.3);
  return {
    normal,
    at: { x: touching.reduce((n, p) => n + p.x, 0) / touching.length, z: touching.reduce((n, p) => n + p.z, 0) / touching.length },
  };
}
// In a pursuit nothing is a crash. Bumping whoever is running pushes them and
// costs the police car nothing, and everything else turns it along the side.
function nudge(other, touch, hit, theirs, closing) {
  const ahead = { x: -Math.sin(vehicle.yaw), z: -Math.cos(vehicle.yaw) },
    along = (v) => v.x * ahead.x + v.z * ahead.z;
  if (other?.suspect && ["cruise", "flee", "yield"].includes(other.state)) {
    speed = Math.min(speed, Math.max(along(theirs), along({ x: hit.a.vx, z: hit.a.vz }), 0) * 3.6);
    if (closing < 2.5) return false;
    const back = { at: touch.at, normal: { x: -touch.normal.x, z: -touch.normal.z } },
      dent = dentOn(other, back, closing);
    if (dent.power > (other.dent?.power ?? 0)) other.dent = dent;
    scars.burst(touch, closing, [life.paintOf(other)]);
    shake = Math.max(shake, Math.min(0.3, closing / 30));
    if (!muted) life.force.sound?.crash(Math.min(0.7, closing / 18));
    life.shift.rammed(other, closing);
    return true;
  }
  const slip = Math.abs(ahead.x * touch.normal.z - ahead.z * touch.normal.x);
  speed = Math.min(speed, Math.max(11, speed * slip));
  return false;
}
// Racing is a contact sport: paint and some speed, never a spin or a policeman.
function rub(rival, touch, closing) {
  games.bump(rival, closing);
  const ahead = { x: -Math.sin(vehicle.yaw), z: -Math.cos(vehicle.yaw) },
    square = Math.max(0, -(ahead.x * touch.normal.x + ahead.z * touch.normal.z));
  speed = Math.max(0, speed - Math.min(speed, closing * 3.6 * square * 0.8));
  if (closing < 1.5) return false;
  scars.burst(touch, closing, [car.userData.paint]);
  if (closing > 5) {
    damage.hit(vehicle, touch, closing * 0.35);
    showDamage();
  }
  shake = Math.max(shake, Math.min(0.5, closing / 18));
  if (!muted) closing > 3 ? life.force.sound?.crash(Math.min(0.6, closing / 18)) : life.force.sound?.scrape();
  return false;
}
// Whatever is in the way: traffic, police, and the cars in a race.
function blocked(from, to, lead) {
  const a = life.contact(from, to, lead),
    b = games?.contact(from, to);
  return !b || (a && a.fraction <= b.fraction) ? a : b;
}
let games = null; // the events, once the city stands
let nitro = 0; // seconds of race fuel left
function impact(other, touch) {
  const way = reverse ? -1 : 1,
    going = motion ? { x: motion.vx, z: motion.vz } : velocity(vehicle.yaw, (speed / 3.6) * way);
  const theirs = other ? velocity(other.yaw, other.speed || 0) : { x: 0, z: 0 };
  const hit = rebound(vehicle, other, going, theirs, touch, other ? 0.5 : 1);
  const { closing } = hit;
  if (pursuing()) return nudge(other, touch, hit, theirs, closing);
  if (other?.rival) return rub(other, touch, closing);
  if (closing > 4) games?.bump(other, closing);
  const result = accident(speed, vehicle, other, reverse, touch.normal);
  const mph = speed / KM,
    ahead = { x: -Math.sin(vehicle.yaw) * way, z: -Math.cos(vehicle.yaw) * way };
  const along = (v) => v.x * ahead.x + v.z * ahead.z;

  // Brushing along something costs paint and speed, not control of the car.
  if (closing < 2.5) {
    const left = { x: going.x + touch.normal.x * closing, z: going.z + touch.normal.z * closing };
    const was = speed;
    speed = motion ? 0 : Math.max(0, Math.min(speed, along(left) * 3.6 * 0.985));
    if (motion) motion = null;
    if (was > 14 && !motion) {
      scars.scrape(touch.at, touch.normal, 3, speed / 14);
      shake = Math.max(shake, 0.14);
      if (!damage.dents.some((d) => Math.hypot(d.x - dentOn(vehicle, touch, 2).x, d.z - dentOn(vehicle, touch, 2).z) < 0.9)) {
        damage.hit(vehicle, touch, 2.6);
        showDamage();
        if (!muted) life.force.sound?.scrape();
      }
    }
    if (speed < 2) {
      speed = 0;
      order = null;
      conversation.clear();
      if (!impactTimer) say(other ? "Traffic · lane blocked" : "Road edge · S to reverse");
    }
    return false;
  }

  // A police car that pushes a suspect off the road is built for it.
  if (other?.suspect) {
    const rest = Math.max(0, along({ x: hit.a.vx, z: hit.a.vz }));
    speed = Math.min(speed, rest * 3.6);
    damage.hit(vehicle, touch, closing * 0.3);
    showDamage();
    scars.burst(touch, closing, [car.userData.paint, life.paintOf(other)]);
    const back = { at: touch.at, normal: { x: -touch.normal.x, z: -touch.normal.z } },
      dent = dentOn(other, back, closing);
    if (dent.power > (other.dent?.power ?? 0)) other.dent = dent;
    shake = Math.max(shake, Math.min(0.7, closing / 16));
    if (!muted) life.force.sound?.crash(Math.min(1, closing / 14));
    life.shift.rammed(other, closing);
    return true;
  }
  // City Chase has nobody to rescue: no civilians and no ambulance.
  if (!cityChase) life.rescue.crash({ car: other, closing });
  order = null;
  if (nav) nav = null;
  conversation.clear();
  damage.hit(vehicle, touch, other ? closing : closing * 0.8);
  showDamage();
  scars.burst(touch, closing, other ? [car.userData.paint, life.paintOf(other)] : [car.userData.paint, 0x8a8782]);
  if (other) {
    const back = { at: touch.at, normal: { x: -touch.normal.x, z: -touch.normal.z } },
      dent = dentOn(other, back, closing);
    if (other.id >= 0) knock(other, hit.b, dent);
    else if (dent.power > (other.dent?.power ?? 0)) other.dent = dent;
    // A cruiser in the chase is stunned by a knock and wrecked by a hard one.
    const wrecked = other.police && other.id < 0 && life.police.rammed(other, closing);
    if (wrecked) say(other.bike ? "Bike down · Rider on foot" : "Cruiser wrecked · Officers on foot");
    else if (other.police && !other.wrecked) other.active = true;
    other.speed = 0;
  }
  shake = Math.max(shake, Math.min(1, closing / 14));
  if (!muted) {
    life.force.sound?.crash(Math.min(1, closing / 14));
    if (closing > 6) life.force.sound?.glass();
  }
  // A light hit leaves the driver in control. A hard one does not.
  const rest = along({ x: hit.a.vx, z: hit.a.vz });
  if (!motion && closing < 5 && rest > 5) speed = Math.min(speed, rest * 3.6);
  else {
    motion = { ...hit.a };
    speed = 0;
    reverse = false;
    gears.clear();
  }
  impactTimer = Math.max(impactTimer, closing > 7 ? 9 : 4);
  const what = other?.police ? "Police car" : other ? "Traffic" : "Road edge";
  say((result?.label ?? "Collision") + " · " + what);
  // Being hit while standing still is not the player's fault.
  if (result?.reported && mph > 5 && !onDuty) {
    const event = life.police.collision({ other, mph, closing, at: touch.at });
    if (event) say(event);
  }
  return true;
}
// The car slides until the tyres grip, leaving rubber on the road.
function skidding(dt) {
  const tyres = (p) =>
    ride.rig.wheels.map(({ position: { x, z } }) => ({
      x: p.x + x * Math.cos(p.yaw) + z * Math.sin(p.yaw),
      z: p.z - x * Math.sin(p.yaw) + z * Math.cos(p.yaw),
    }));
  const before = tyres(vehicle),
    to = slide(vehicle, motion, dt),
    hit = blocked(vehicle, to);
  if (hit) {
    if (drivable(hit.at.x, hit.at.z)) Object.assign(vehicle, hit.at);
    impact(hit.other, contact(vehicle, hit.other));
  } else if (!drivable(to.x, to.z)) {
    // Sliding sideways through the railing counts as well.
    const { vx, vz } = motion;
    if (sea.dive({ x: vehicle.x, z: vehicle.z, yaw: Math.atan2(-vx, -vz) }, Math.hypot(vx, vz))) return;
    const edge = kerb(vehicle),
      into = -(motion.vx * edge.normal.x + motion.vz * edge.normal.z);
    if (into > 2.5) impact(null, edge);
    else if (motion) {
      motion.vx += edge.normal.x * into;
      motion.vz += edge.normal.z * into;
      motion.spin *= 0.6;
      if (Math.hypot(motion.vx, motion.vz) < 0.4) motion = null;
    }
  } else Object.assign(vehicle, to);
  const after = tyres(vehicle);
  before.forEach((p, i) => scars.skid(p, after[i], 0.62));
  if (motion?.still) motion = null;
  if (!motion) recovery = Math.max(recovery, 0.5);
}
// ---- Weather ------------------------------------------------------------------
// Lightning, the thunder that follows it, and what rain and wind sound like
// from where the player is.
const lightning = new Lightning(),
  bolt = bolts(scene);
function weatherwatch(dt) {
  const { climate } = sky,
    me = walker ?? vehicle,
    { strike, thunder } = lightning.update(dt, climate.storm);
  climate.flash = lightning.flash;
  if (strike) bolt.strike(strike, cam.position);
  bolt.update(lightning.flash);
  if (!weather) return;
  const place = life.room || life.hub.busy ? "indoors" : walker ? "street" : third || sea.boat ? "car" : "cabin";
  weather.update({ rain: climate.rain, storm: climate.storm, gale: gale.value, place, speed: walker ? 0 : speed / 3.6, quiet: muted || !!sea.film });
  if (thunder && !muted) weather.thunder(thunder, heading());
  // A strike nearby can be felt.
  if (thunder?.far < 450) shake = Math.max(shake, 0.16);
}
// Smoke from a ruined engine bay, and the Garage puts everything right.
function wearAndTear(dt) {
  const { front } = damage;
  smoking -= dt;
  if (damage.total > 0.3 && front > 0.5 && smoking <= 0 && !life.room) {
    const bad = damage.total > 0.7,
      s = Math.sin(vehicle.yaw),
      c = Math.cos(vehicle.yaw),
      x = (Math.random() - 0.5) * 0.7;
    smoking = bad ? 0.09 : 0.2;
    scars.puff({ x: vehicle.x + x * c - 1.6 * s, y: 0.85, z: vehicle.z - x * s - 1.6 * c }, bad ? 0.12 : 0.85, bad ? 0.42 : 0.2);
  }
  const here = !walker && damage.dents.length && speed === 0 && !motion && !life.police.unit && places.Garage && distance(vehicle, places.Garage) < 9;
  repairing = here ? repairing + dt : 0;
  if (repairing > 1.4) {
    repairing = 0;
    const paid = life.repair(damage.cost);
    damage.repair();
    showDamage();
    tone(520, 0.2);
    tone(780, 0.35);
    say("Garage · Repaired" + (paid ? " · −" + world.money + paid : " · On the house"));
  }
  scars.update(dt, sky.climate.day);
}
let shake = 0,
  slew = 0,
  stage,
  lookGoal = null;
const conversation = new Conversation();
const mic = microphone(act, () => {
  if (!paused) act({ mode: "Pause" });
}, (text) => gps.hear(text), (text) => life.hear(text));
const { speak, quiet } = voices({ muted: () => muted, hush: (ms) => mic.hush(ms) });
const life = cityLife(scene, town, vehicle, {
  games: () => games,
  walker: () => walker,
  paused: () => paused,
  stopped: () => speed < 0.2,
  curve: () => (reverse ? 0 : steer * curl(speed, model.grip)),
  speak,
  quiet,
  renderer,
  camera: cam,
  time: () => sky.climate.label.slice(0, 5),
  weather: () => sky.climate.label.split("·").at(-1).trim(),
  forecast: () => climates[(sky.climate.index + 1) % climates.length],
  audio: () => ctx,
  muted: () => muted,
  listening: () => mic.active(),
  ear: () => ({ x: cam.position.x, z: cam.position.z, yaw: cam.rotation.y }),
  // Whoever is walking about, to talk to or knock over.
  crowd: people,
  onTrafficImpact(other) {
    if(pursuing())return;
    if(!walker && !nav && !sea.mode && !held() && !impactTimer && !life.police.scene)impact(other, contact(vehicle, other));
  },
  shake: (amount) => (shake = Math.max(shake, amount)),
  // A cruiser hits the rear corner: the car slews round and loses its speed.
  spin() {
    nav = null;
    order = null;
    speed *= 0.2;
    slew = 3.4;
    shake = 1;
  },
  allowed,
  say,
  interrupt() {
    interrupt();
    conversation.clear();
    keys.clear();
  },
  route(plan) {
    nav = plan;
    look = pitch = 0;
    order = null;
    reverse = false;
    gears.clear();
  },
  exitCar() {
    seat(true);
  },
  seatCar() {
    if (walker) seat(false);
  },
  canSwap: () => speed < 0.2 && !motion && !sea.mode,
  // The car on the water, and how fast it can go there.
  sea: () => ({ mode: sea.mode, boat: sea.boat, v: sea.v, full: knots() }),
  bumped({ closing, normal, at, quiet }) {
    shake = Math.max(shake, Math.min(0.7, closing / 10));
    if (closing > 3) {
      damage.hit(vehicle, { at, normal }, closing * 0.5);
      showDamage();
    }
    if (!muted && !quiet && closing > 1.5) life.force.sound?.crash(Math.min(0.6, closing / 14));
  },
  // Whatever the garage says is being driven, here or somewhere else.
  changeCar(at, fresh = false) {
    if (at) Object.assign(vehicle, at);
    if (fresh) {
      damage.repair();
      showDamage();
    }
    speed = 0;
    order = nav = null;
    const { current } = life.garage;
    drive(current.id, life.garage.paint()[1]);
  },
  heading: () => nav?.name,
  trip: () => lastTrip,
  hour: () => sky.climate.hour,
  light: () => sky.climate,
  setHour(hour) {
    sky.climate.hour = hour;
    lightsOn = null;
  },
  // Sprint to the car and get in, as long as no movement key is held.
  board() {
    if (!keys.moving) perform({ mode: "Enter" });
  },
  // Out of the car and into handcuffs. From here the police move the player.
  arrest() {
    interrupt();
    conversation.clear();
    keys.clear();
    if (!walker) seat(true);
    walker.stop();
    footThird = true;
    look = pitch = 0;
    custodyCam = null;
    say("Under arrest");
  },
  seated() {
    footThird = false;
    look = pitch = 0;
    if (!$("phone").hidden) gps.show(false);
  },
  // Back on the street next to the car, a little later in the day.
  freed(hour) {
    walker = null;
    if (sea.mode) {
      // They pulled the car out and left it by the river.
      const z = T.MathUtils.clamp(Math.round((vehicle.z - 60) / 120) * 120 + 60, -2340, 300);
      Object.assign(vehicle, { x: laneSign * 6.1, z, yaw: 0 });
      sea.reset();
      keyTips(true);
      life.police.afloat = false;
      town.quay.mend();
    }
    seat(true);
    sky.climate.hour = hour;
    lightsOn = null;
    custodyCam = null;
  },
  setWalker(w, third = footThird) {
    walker = w;
    walker.stop();
    footThird = third;
    look = pitch = 0;
    keys.clear();
    nav = null;
    conversation.clear();
  },
});
games = activities(scene, town, vehicle, life, {
  say,
  tone,
  walker: () => walker,
  me: () => ({
    x: (walker ?? vehicle).x, z: (walker ?? vehicle).z, yaw: vehicle.yaw, v: walker || sea.mode ? 0 : speed / 3.6, driving: !walker && !sea.mode,
    stolen: life.garage.current.id === "stolen" ? life.state.stolen?.kind : "",
  }),
  thud(amount) {
    shake = Math.max(shake, amount);
    if (!muted) life.force.sound?.crash(amount);
    if (amount > 0.2) speed *= 0.94;
  },
  halt() {
    speed = 0;
    order = null;
    if (nav) nav = null;
    conversation.clear();
    walker?.stop();
  },
  place(at) {
    if (walker) seat(false);
    Object.assign(vehicle, { x: at.x, z: at.z, yaw: at.yaw });
    speed = steer = slew = recovery = impactTimer = 0;
    motion = nav = order = null;
    reverse = false;
    gears.clear();
    look = pitch = 0;
  },
  onFoot(w) {
    if (!walker) seat(true);
    walker = w;
    footThird = true;
    look = pitch = 0;
  },
  seat() {
    if (walker) seat(false);
  },
  view() {
    look = pitch = 0;
  },
  repair() {
    damage.repair();
    showDamage();
  },
  boost: (seconds) => (nitro = seconds),
  // A stolen car is handed in, and your own is waiting.
  handOver() {
    life.garage.take(life.garage.owned[0]);
    const { current } = life.garage;
    drive(current.id, life.garage.paint()[1]);
    damage.repair();
    showDamage();
    speed = 0;
  },
});
const gps = phone(act, life, {
  clock() {
    const minutes = Math.floor(sky.climate.hour * 60) % 1440;
    return String(Math.floor(minutes / 60)).padStart(2, "0") + ":" + String(minutes % 60).padStart(2, "0");
  },
  mic,
  speak,
  say,
  position: () => (life.room ? vehicle : walker || vehicle),
  games: () => games,
  state: () => ({
    onFoot: !!walker,
    speed: Math.round(speed / KM),
    weather: sky.climate.label,
    route: nav?.name,
    remaining:nav?Math.max(0,Math.ceil(nav.length-nav.s)):0,
    progress:nav?.s??0,
    routeId:nav,
    notice:$("notice").textContent,
    autopilot:!!nav&&!nav.foot,
    hour:sky.climate.hour,
    muted,
    paused,
  }),
});

function say(message) {
  const notice = $("notice");
  if (notice.textContent !== message) notice.textContent = message;
  // Long enough to read, then out of the way.
  notice.classList.add("on");
  clearTimeout(say.timer);
  say.timer = setTimeout(() => notice.classList.remove("on"), 4200 + message.length * 70);
  mic.feedback(message);
}
function audio() {
  if (!ctx) {
    ctx = new AudioContext();
    motor = engine(ctx);
    weather = weatherSound(ctx);
  }
  if (ctx.state !== "running")
    ctx.resume().catch(() => say("Tap to enable audio"));
}
addEventListener("pointerdown", audio);
function tone(frequency, length) {
  if (!ctx || muted) return;
  const osc = ctx.createOscillator(),
    g = ctx.createGain();
  osc.frequency.value = frequency;
  osc.connect(g).connect(ctx.destination);
  g.gain.value = 0.085;
  g.gain.exponentialRampToValueAtTime(0.0001, ctx.currentTime + length);
  osc.start();
  osc.stop(ctx.currentTime + length);
}
// The keys that matter right now, as little keycaps.
function keyTips(out) {
  const keys = out === "boat"
    ? { W: "Throttle", S: "Astern", "A D": "Steer", G: "Phone", N: "Ara", V: "View" }
    : out
    ? { "↑ ↓": "Run", "← →": "Camera", F: "Use", ...(onDuty ? { "1–5": "Decide", Z: "Next target" } : { X: "Rob", Q: "Punch" }), Space: "Jump", V: "View" }
    : onDuty
    ? { W: "Drive", S: "Brake", "A D": "Steer", Q: "Siren", Z: "Next target", F: "Exit", V: "View" }
    : { W: "Drive", S: "Brake", "A D": "Steer", F: "Exit", G: "Phone", N: "Ara", C: "Cars", V: "View" };
  $("tip").replaceChildren(
    ...Object.entries(keys).map(([key, name]) => {
      const item = document.createElement("span");
      for (const k of key.split(" ")) item.append(Object.assign(document.createElement("kbd"), { textContent: k }));
      item.append(name);
      return item;
    }),
  );
  // They fade once you have had time to read them; H brings the whole list.
  $("tip").classList.remove("fresh");
  void $("tip").offsetWidth;
  $("tip").classList.add("fresh");
}
keyTips(false);
function heading() {
  return vehicle.yaw;
}
function seat(out) {
  nav = null;
  reverse = false;
  gears.clear();
  steer = 0;
  speed = 0;
  order = null;
  exit = false;
  look = pitch = 0;
  keys.clear();
  if (out) {
    footThird = true;
    const a = heading();
    for (const side of Math.abs(vehicle.x - 127) < 1 &&
    Math.abs(vehicle.z + 60) < 2
      ? [2.6, -2.6]
      : [-2.6 * laneSign, 2.6 * laneSign]) {
      const x = vehicle.x + side * Math.cos(a),
        z = vehicle.z - side * Math.sin(a);
      if (town.walkable(x, z)) {
        walker = new Walker(x, z, a);
        break;
      }
    }
    if (!walker)
      walker = new Walker(
        vehicle.x - 3 * Math.sin(a),
        vehicle.z - 3 * Math.cos(a),
        a,
      );
    if(region==="uk" && distance(vehicle,places.Airport)<.15)
      walker=new Walker(entrance-5.4,aisle,-Math.PI/2);
  } else walker = null;
  document.body.classList.toggle("walking", out);
  $("enter").querySelector("span").textContent = out ? "Get in" : "Get out";
  $("move").querySelector("span").textContent = out ? "Walk" : "Drive";
  $("unit").textContent = out ? "STEPS" : "MPH";
  keyTips(out);
}
function interrupt() {
  nav = null;
  exit = false;
  pending = null;
  order = null;
  walker?.stop();
}
// In handcuffs the police move the player. In a cell they can walk around.
const held = () => !!life.police.custody && life.police.custody !== "jail";
const indoorsOnly = ["Walk", "Run", "Back", "Steps", "Stop", "Left", "Right", "Around", "Up", "Down", "Center", "Turn"];
// Space moves a trial along.
const hurry = () => life.police.custody === "court" && life.force.trial.skip();
function act(next) {
  if (life.hub.busy) return;
  if (
    life.police.custody &&
    !(life.police.custody === "jail" && indoorsOnly.includes(next.mode)) &&
    !["Pause", "Resume", "Restart", "Quiet", "Sound", "Help", "Close", "First", "Third", "Hide"].includes(next.mode)
  ) {
    say("In custody");
    return;
  }
  if (
    paused &&
    ![
      "Stop",
      "Clear",
      "Cancel",
      "Restart",
      "Pause",
      "Resume",
      "Help",
      "Close",
      "Phone",
      "Hide",
      "Ara",
      "Cars",
      "QueueStatus",
      "UndoQueue",
      "ClearQueue",
    ].includes(next.mode)
  ) {
    say("Paused · say resume");
    return;
  }
  const busy = !!(
    nav ||
    walker?.remaining ||
    exit ||
    (order && !order.reported)
  );
  if (next.mode === "Replace" && !paused) interrupt();
  const action = conversation.resolve(next, busy);
  if (action.mode === "Queued") {
    say("Queued · " + describe(conversation.queue.at(-1)));
    return;
  }
  if (action.mode === "Phone" && walker && !nav)
    conversation.question = { topic: "destination", travel: "walk" };
  execute(
    action,
    next.mode === "Sequence" || next.mode === "Then" || next.mode === "Replace",
  );
}
// Instant actions (e.g. headlights) do not have an arrival callback.
const immediate = new Set([
  "Horn",
  "Lights",
  "Dark",
  "Day",
  "Dawn",
  "Evening",
  "Night",
  "Rain",
  "Sunny",
  "Cloudy",
  "Fog",
  "Storm",
  "First",
  "Third",
  "Quiet",
  "Sound",
  "Left",
  "Right",
  "Forward",
  "Up",
  "Down",
  "Around",
  "Center",
  "Car",
  "Sea",
  "SpeedStatus",
  "TripStatus",
  "Conditions",
  "QueueStatus",
]);
function execute(action, chain) {
  while (action) {
    perform(action);
    if (!chain || paused || !immediate.has(action.mode)) return;
    action = conversation.next();
  }
}
function advance() {
  execute(conversation.next(), true);
}
function showQueue() {
  const list = conversation.queue;
  const label = list.length
    ? "Up next   ·   " +
      list.slice(0, 3).map(describe).join("   →   ") +
      (list.length > 3 ? "  +" + (list.length - 3) : "")
    : "";
  const el = $("backlog");
  if (el.textContent !== label) el.textContent = label;
  el.hidden = !label;
}
function perform(next) {
  const { mode } = next;
  if (
    life.shop &&
    ["Navigate", "Enter", "Restart", "Park", "Landmark"].includes(mode)
  )
    life.leave();
  if (mode === "QueueStatus")
    return say(
      conversation.queue.length
        ? "Next · " +
            describe(conversation.queue[0]) +
            " (" +
            conversation.queue.length +
            " queued)"
        : "Nothing queued",
    );
  if (mode === "SpeedStatus") return say(Math.round(speed / KM) + " mph");
  if (mode === "UndoQueue") {
    const removed = conversation.queue.pop();
    return say(removed ? "Removed · " + describe(removed) : "Nothing queued");
  }
  if (mode === "ClearQueue") {
    conversation.clear();
    return say("Queue cleared");
  }
  if (mode === "Skip") {
    if (!conversation.queue.length) return say("Nothing queued");
    if (paused) return say("Paused · say resume");
    interrupt();
    advance();
    return;
  }
  if (mode === "Unconfirmed") return say("Say accelerate to a speed");
  if (mode === "Adjust") {
    const mph = T.MathUtils.clamp(
      Math.round(speed / KM) + next.delta,
      0,
      model.top,
    );
    return perform({ mode: "Target", mph });
  }
  if (mode === "Ask" && next.topic === "speed") {
    conversation.question = next;
    return say("How fast? Say a number up to " + model.top + " mph");
  }
  if (
    [
      "Stop",
      "Clear",
      "Exit",
      "Drive",
      "Target",
      "Hold",
      "Boost",
      "Cancel",
    ].includes(mode) &&
    !(mode === "Target" && next.mph > 0)
  )
    nav = null;
  if (mode === "Phone" || mode === "Hide" || mode === "Ara" || mode === "Cars" || mode === "News") {
    gps.show(mode !== "Hide", { Ara: "nova", Cars: "cars", News: "news" }[mode] ?? "home");
    if (!nav && !exit && !walker?.remaining && conversation.queue.length)
      advance();
    else if (mode === "Hide" && !nav)
      say(walker ? "On foot" : third ? "Chase camera" : "Driver’s seat");
    return;
  }
  if (mode === "Cancel") {
    act({ mode: "Stop" });
    return;
  }
  if (mode === "Clear") {
    order = null;
    exit = false;
    pending = null;
    walker?.stop();
    return;
  }
  if (mode === "Help" || mode === "Close") {
    $("guide").hidden = mode === "Close";
    return;
  }
  if (mode === "Restart") {
    recovery=impactTimer=0;
    motion=null;
    ride.rig.hazards.visible=false;
    damage.repair();
    showDamage();
    scars.clear();
    sea.reset();
    wetTyres = false;
    town.quay.mend();
    games.reset();
    nitro = 0;
    document.body.classList.remove("film");
    life.police.reset();
    life.force.reset();
    life.reset();
    conversation.last = null;
    Object.assign(vehicle, { x: 120 + laneSign * 2.2, z: 60, yaw: 0 });
    gps.show(false);
    nav = null;
    third = true;
    seat(false);
    act({ mode: "Resume" });
    return;
  }
  if (mode === "Pause" || mode === "Resume") {
    paused = mode === "Pause";
    if (walker?.manual) walker.stop();
    keys.clear();
    $("pause").classList.toggle("play", paused);
    $("banner").hidden = !paused;
    $("banner").textContent = "Paused";
    if (paused && !life.police.custody) {
      const row = document.createElement("div");
      for (const [label, go] of [["Resume", () => act({ mode: "Resume" })], ["Switch life", () => start.show()]])
        row.append(Object.assign(document.createElement("button"), { textContent: label, onclick: go }));
      $("banner").append(row);
    }
    say(paused ? "Paused · say resume" : "Exploring");
    return;
  }
  if (paused) {
    if (mode === "Stop") {
      speed = 0;
      order = null;
      walker?.stop();
      exit = false;
      pending = null;
    }
    say("Paused · say resume");
    return;
  }
  if (mode === "TripStatus") {
    if (!nav)
      return say(
        conversation.last
          ? "Last destination · " + conversation.last
          : "No active route",
      );
    return say(
      (nav.foot ? "Walking to " : "Driving to ") +
        nav.name +
        " · " +
        Math.ceil(nav.length - nav.s) +
        " m left",
    );
  }
  if (mode === "Conditions") return say(sky.climate.label);
  if (mode === "Ask" && next.topic === "destination") {
    gps.show(true, "maps");
    conversation.question = next;
    return say("Where to? Say garage, marina or city center");
  }
  if (mode === "Ask" || (mode === "Park" && !next.side)) {
    conversation.question = mode === "Ask" ? { mode: "Turn" } : next;
    return say(
      mode === "Ask" ? "Turn left or right?" : "Park on the left or right?",
    );
  }
  if (
    nav?.foot &&
    [
      "Walk",
      "Run",
      "Steps",
      "Back",
      "Turn",
      "Enter",
      "Left",
      "Right",
      "Around",
      "Forward",
    ].includes(mode)
  ) {
    nav = null;
    walker.stop();
  }
  if (
    mode === "Navigate" &&
    (next.travel === "walk" ||
      next.travel === "run" ||
      (next.travel === "auto" && walker))
  ) {
    if (!walker) {
      conversation.queue.unshift(next);
      perform({ mode: "Exit" });
      return;
    }
    walker.stop();
    nav = null;
    conversation.last = next.destination;
    gps.show(true, "maps");
    const walkToDesk = region==="uk" && next.destination==="Airport";
    const plan = footpath(walker, next.destination, allowed, walkToDesk ? {x:desk,z:aisle} : undefined);
    if (!plan) {
      say("Already near " + next.destination + " or path blocked");
      conversation.clear();
      return;
    }
    nav = plan;
    walker.startSteps = walker.steps;
    walker.start({ run: next.travel === "run" });
    look = pitch = 0;
    say((walker.run ? "Running to " : "Walking to ") + nav.name);
    return;
  }
  if (mode === "Turn" && walker) {
    perform({ mode: next.side === "right" ? "Right" : "Left" });
    advance();
    return;
  }
  if (sea.mode && ["Navigate", "Landmark", "Park", "Turn"].includes(mode)) {
    conversation.clear();
    return say("Take a slipway ashore first");
  }
  if (["Navigate", "Landmark", "Park", "Turn"].includes(mode)) {
    const plan =
      mode === "Navigate"
        ? route(vehicle, next.destination)
        : nearby(vehicle, next, town.buildings, speed);
    if (!plan) {
      conversation.clear();
      if (mode === "Park") conversation.question = next;
      return say(
        mode === "Park"
          ? "No space there · Try the other side"
          : mode === "Turn"
            ? "No turn there · Try the other direction"
            : "No stop sign ahead",
      );
    }
    if (walker && chased() && distance(walker, vehicle) > REACH) {
      conversation.queue.unshift(next);
      perform({ mode: "Enter" });
      return;
    }
    if (walker) seat(false);
    if (mode === "Navigate") conversation.last = next.destination;
    pending = null;
    exit = false;
    order = null;
    keys.clear();
    reverse = false;
    gears.clear();
    look = pitch = 0;
    nav = plan;
    if (mode === "Navigate") gps.show(true, "maps");
    say(
      (mode === "Navigate" ? "Driving to " : "") +
        nav.name +
        (conversation.queue[0]?.mode === "Exit" ? " · then get out" : ""),
    );
    return;
  }
  if (mode === "Target" && nav && !nav.foot && next.mph > 0) {
    nav.limit = (next.mph * KM) / 3.6;
    say("Route speed · " + next.mph + " mph");
    return;
  }
  if (mode === "Exit") {
    if (walker) {
      walker.stop();
      say("Already on foot");
      advance();
      return;
    }
    if (sea.mode) return say("You are on the water · Slipways go ashore");
    if (slipAt(vehicle.x, vehicle.z)?.along > 0) return say("Drive up to the street first");
    if (speed > 0.01) {
      exit = true;
      order = { mode: "Stop", elapsed: 0 };
      say("Stopping to get out");
    } else {
      seat(true);
      advance();
    }
    return;
  }
  if (mode === "Enter") {
    // With an alarm or the police behind you, the car is a sprint away.
    if (walker && chased() && distance(walker, vehicle) > REACH) {
      if (nav?.board) return;
      const plan = footpath(walker, "your car", allowed, vehicle);
      if (!plan) return say("No clear path to the car");
      plan.board = true;
      nav = plan;
      walker.start({ sprint: true });
      say("Sprinting to your car");
    } else if (walker) {
      if (chased()) { life.force.cue("door", { ...vehicle }); say("In car · Drive"); }
      seat(false);
      advance();
    } else {
      exit = false;
      pending = null;
      say("In car");
      advance();
    }
    return;
  }
  if (mode === "Quiet" || mode === "Sound") {
    muted = mode === "Quiet";
    $("sound").classList.toggle("off", muted);
    say(muted ? "Muted" : "Sound on");
    return;
  }
  if (mode === "Horn") {
    tone(365, 0.65);
    tone(453, 0.65);
    say("Horn");
    return;
  }
  if (
    [
      "Day",
      "Night",
      "Evening",
      "Dawn",
      "Rain",
      "Fog",
      "Storm",
      "Sunny",
      "Cloudy",
    ].includes(mode)
  ) {
    sky.climate.set(mode);
    lightsOn = null;
    say({ Evening: "Sunset", Storm: "Thunderstorm" }[mode] ?? mode);
    return;
  }
  if (mode === "Lights" || mode === "Dark") {
    lightsOn = mode === "Lights";
    say(lightsOn ? "Headlights on" : "Headlights off");
    return;
  }
  if (mode === "First" || mode === "Third") {
    if (walker) {
      footThird = mode === "Third";
      look = pitch = 0;
      say(footThird ? "Follow camera" : "First person");
      return;
    }
    third = mode === "Third";
    look = pitch = 0;
    say(third ? "Outside view" : "Driver’s seat");
    return;
  }
  if (
    [
      "Left",
      "Right",
      "Around",
      "Forward",
      "Up",
      "Down",
      "Center",
      "Car",
      "Sea",
    ].includes(mode)
  ) {
    let a = walker ? walker.yaw : heading() + look;
    if (mode === "Left" || mode === "Right")
      a += ((mode === "Left" ? 1 : -1) * (next.degrees || 90) * Math.PI) / 180;
    if (mode === "Around") a += Math.PI;
    if (mode === "Forward") a = heading();
    if (mode === "Sea") a = Math.PI / 2;
    if (mode === "Car" && walker)
      a = Math.atan2(walker.x - vehicle.x, walker.z - vehicle.z);
    pitch =
      mode === "Up"
        ? 0.44
        : mode === "Down"
          ? -0.64
          : mode === "Car" && walker
            ? -0.32
            : 0;
    if (walker) {
      walker.yaw = a;
      look = 0;
    } else look = a - heading();
    say(mode === "Car" ? "Car in view" : "Looking " + mode.toLowerCase());
    return;
  }
  if (["Steps", "Walk", "Back", "Run"].includes(mode)) {
    if (!walker) {
      pending = next;
      perform({ mode: "Exit" });
      return;
    }
    // Set off in the direction the camera is looking.
    walker.yaw += look;
    look = 0;
    walker.startSteps = walker.steps;
    walker.start({
      ...next,
      sprint: hurried(),
      direction: mode === "Back" ? "back" : next.direction,
      run: mode === "Run" || next.run,
    });
    say(
      next.count
        ? "Moving " + next.count + " steps"
        : walker.sprint
          ? "Sprinting"
          : walker.run
            ? "Running"
            : "Walking",
    );
    return;
  }
  if (walker) {
    if (mode === "Stop") {
      walker.stop();
      say("Standing");
      advance();
    } else if (mode === "Drive" || mode === "Boost")
      perform({ mode: mode === "Drive" ? "Walk" : "Run" });
    else {
      conversation.clear();
      say("Say get in to drive");
    }
    return;
  }
  if (!["Drive", "Boost", "Target", "Stop", "Hold"].includes(mode)) return;
  if (mode === "Drive" || mode === "Boost" || mode === "Target")
    look = pitch = 0;
  if (mode === "Hold" || (next.down && next.mph * KM > speed))
    next = { mode: "Target", mph: speed / KM };
  pending = null;
  exit = false;
  order = { ...next, elapsed: 0 };
  say(
    order.mode === "Target"
      ? "Target " + Math.round(order.mph) + " mph"
      : mode === "Stop"
        ? "Stopping"
        : mode === "Boost"
          ? "Full acceleration"
          : "Driving",
  );
}
$("enter").onclick = () => act({ mode: walker ? "Enter" : "Exit" });
$("move").onclick = () => act(walker ? { mode: "Walk" } : { mode: "Drive" });
$("pause").onclick = () => act({ mode: paused ? "Resume" : "Pause" });
$("restart").onclick = () => act({ mode: "Restart" });
$("sound").onclick = () => act({ mode: muted ? "Sound" : "Quiet" });
$("help").onclick = () => act({ mode: $("guide").hidden ? "Help" : "Close" });
$("close").onclick = () => act({ mode: "Close" });
const editing = target => target.isContentEditable || /^(INPUT|TEXTAREA|SELECT)$/.test(target.tagName);
addEventListener("focusin", e => {
  if (editing(e.target)) keys.clear();
});
onkeydown = (e) => {
  if (life.hub.busy) return;
  // The computer at home takes the keyboard while it is on.
  if (life.computing) return;
  if (life.flying) {
    if (e.code === "Space" && !e.repeat) {
      e.preventDefault();
      life.skipFlight();
    }
    return;
  }
  if (life.ridingCab) {
    if (e.code === "Space" && !e.repeat) {
      e.preventDefault();
      life.skipCabDrive();
    }
    return;
  }
  if (start.open) {
    if (!e.repeat) start.key(e.code);
    return e.preventDefault();
  }
  if (editing(e.target)) {
    if (e.code === "Escape") e.target.blur();
    return;
  }
  if (!paused && !life.room && $("phone").hidden && games.key(e.code, e.repeat)) {
    audio();
    return e.preventDefault();
  }
  if (isMovementKey(e.code)) {
    if (paused || e.altKey || e.ctrlKey || e.metaKey) return;
    e.preventDefault();
  }
  if (e.repeat) return;
  if (e.code === "KeyC" && $("phone").hidden && life.boardCab()) return;
  if (e.code === "KeyF" && $("phone").hidden) {
    if (walker || !$("interact").hidden) life.interact();
    else act({ mode: "Exit" });
    return;
  }
  if (onDuty && $("phone").hidden && !paused && !sea.mode && life.shift.key(e.code)) return audio();
  if (e.code === "KeyX" && onDuty) return;
  if (e.code === "KeyX" && $("phone").hidden) {
    audio();
    life.crime();
    return;
  }
  audio();
  if (sea.film) {
    if (e.code === "Space" && !paused) {
      e.preventDefault();
      sea.skip(vehicle);
    } else if (e.code === "KeyP" || e.code === "Escape") act({ mode: paused ? "Resume" : "Pause" });
    else if (e.code === "KeyR") act({ mode: "Restart" });
    return;
  }
  if (e.code === "Space" && life.police.custody === "court") {
    e.preventDefault();
    return hurry();
  }
  if (e.code === "Space" && walker && life.state.gun && !life.room && !paused && $("phone").hidden) {
    e.preventDefault();
    life.shoot();
    return;
  }
  // On foot, Q throws a punch.
  if (e.code === "KeyQ" && walker && !paused && $("phone").hidden) {
    life.punch();
    return;
  }
  // On foot, Space jumps.
  if (e.code === "Space" && walker && !paused && $("phone").hidden && !held() && !nav?.foot) {
    e.preventDefault();
    if (walker.jump(walker.remaining && walker.sprint ? 1.12 : 1)) tone(150, 0.08);
    return;
  }
  if (isMovementKey(e.code)) keys.press(e.code);
  if (isMovementKey(e.code)) life.takeover();
  const mode = {
    KeyT:
      sky.climate.hour < 6
        ? "Dawn"
        : sky.climate.hour < 12
          ? "Evening"
          : sky.climate.hour < 18
            ? "Night"
            : "Day",
    KeyY: ["Cloudy", "Rain", "Storm", "Fog", "Sunny", "Sunny"][sky.climate.index],
    KeyG: $("phone").hidden ? "Phone" : "Hide",
    KeyN: !$("phone").hidden && !$("nova").hidden ? "Hide" : "Ara",
    KeyE: walker ? "Enter" : "Exit",
    KeyV: (walker ? footThird : third) ? "First" : "Third",
    KeyP: paused ? "Resume" : "Pause",
    KeyR: "Restart",
    KeyH: "Help",
    KeyC: !$("phone").hidden && !$("cars").hidden ? "Hide" : "Cars",
    Escape: !$("phone").hidden
      ? "Hide"
      : $("guide").hidden
        ? paused
          ? "Resume"
          : "Pause"
        : "Close",
  }[e.code];
  if (mode) act({ mode });
};
onkeyup = (e) => keys.release(e.code);
onblur = () => {
  const walking = walker?.remaining;
  keys.clear();
  if (walker?.manual) walker.stop();
  if (!paused && (speed || nav || order || walking))
    act({ mode: "Pause" });
};
// Turn to the officer at the window, then back to the road.
function attend(dt) {
  const now = life.police.scene?.stage === "talk" ? "talk" : "";
  if (now !== stage) {
    // In the driver's seat that means turning to face them and looking up.
    if (!walker && !life.police.custody && (now || stage)) {
      if (third) look = pitch = 0;
      else lookGoal = now ? [laneSign * 1.66, 0.24] : [0, 0];
    }
    stage = now;
  }
  if (lookGoal === null) return;
  if(!stage && (nav || walker || speed>0)){lookGoal=null;look=pitch=0;return;}
  const ease = Math.min(1, dt * 2.6);
  look += (lookGoal[0] - look) * ease;
  pitch += (lookGoal[1] - pitch) * ease;
  if (Math.abs(lookGoal[0] - look) < 0.01) lookGoal = null;
}
renderer.domElement.onpointermove = (e) => {
  if (!e.buttons) return;
  if (walker && !held() && (!footThird || walker.remaining) && !nav?.foot)
    walker.yaw -= e.movementX * 0.005;
  else {
    look -= e.movementX * 0.005;
    lookGoal = null;
  }
  pitch = T.MathUtils.clamp(pitch - e.movementY * 0.005, -1.25, 1.25);
};
// Close enough to reach the door handle, in metres from the car's middle.
const REACH = 3.4;
// Something is behind you: an alarm, or officers on foot.
function chased() {
  return life.hot || (life.police.phase === "chase" && !life.police.scene);
}
// On duty, after somebody who is running away on foot.
const dashing = () => !life.room && !!life.shift?.beat.onFoot;
// Outdoors everybody runs by themselves after the first few steps. Indoors, next
// to a driver at the kerb and with a prisoner it is a walk.
function hurried() {
  if (chased() || dashing()) return true;
  if (!walker?.manual || life.room || held() || walker.offset) return false;
  const { runner, stop } = life.shift?.beat ?? {};
  if (runner || (stop && distance(walker, stop) < 9)) return false;
  return walker.held > 0.35 && distance(walker, vehicle) > 2.8;
}
// The police car in pursuit. Others make way for it, and it does not crash.
const pursuing = () => onDuty && !walker && !sea.mode && !!life.shift?.lead;
// A and D or the left and right arrows turn the camera smoothly for as long as
// they are held. While walking, the player turns along with it.
function pan(dt, turn) {
  if (!turn) return;
  const panning = turn * 2.65;
  if (held()) look = T.MathUtils.clamp(look + panning * dt, -1.5, 1.5);
  // The cell is watched by a camera on the wall, so there the player turns.
  else if ((walker.remaining && !nav?.foot) || !footThird || life.police.custody) walker.yaw += panning * dt;
  else look += panning * dt;
}
function allowed(x, z) {
  if (life.room) return life.room.allowed(x, z);
  const dx = x - vehicle.x,
    dz = z - vehicle.z,
    c = Math.cos(heading()),
    s = Math.sin(heading());
  return (
    town.walkable(x, z) &&
    (Math.abs(dx * c - dz * s) > 1.4 || Math.abs(dx * s + dz * c) > 2.67)
  );
}
let filmed = 50; // the lens of the cutscene camera
let unseen = false; // set by the development stepper to skip the rendering
function nearPlane(near) {
  if (cam.near === near) return;
  cam.near = near;
  cam.updateProjectionMatrix();
}
let lastDraw = 0;
function draw() {
  if (unseen) return;
  const beat = Math.min(0.1, (performance.now() - lastDraw) / 1000);
  lastDraw = performance.now();
  if (life.room && !hall.on) {
    nearPlane(0.09);
    const room = life.draw(cam, footThird, sky.climate.seconds, pitch, look);
    if (!room.environment) {
      const studio = new T.PMREMGenerator(renderer);
      room.environment = studio.fromScene(new RoomEnvironment(), 0.04).texture;
      room.environmentIntensity = life.room.reflections ?? 0.45;
      studio.dispose();
    }
    gps.update(vehicle, null);
    showQueue();
    renderFrame(room);
    return;
  }
  const a = heading(),
    sin = Math.sin(a),
    cos = Math.cos(a);
  car.position.set(vehicle.x, sea.y, vehicle.z);
  car.rotation.set(sea.pitch, a, sea.roll, "YXZ");
  car.visible = !!walker || third || sea.film;
  cabin.root.visible = !car.visible;
  cabin.root.position.set(-laneSign * 0.31, 1.12 + model.eye, 0).applyEuler(car.rotation).add(car.position);
  cabin.root.rotation.copy(car.rotation);
  boats.hull(car, ride.rig, third || walker || sea.film ? sea.k : 0);
  avatar(life.police.scene?.water || life.ridingCab || games.riding ? null : walker, footThird, sky.climate.seconds);
  if (sea.film) {
    const { x, y, z, look: at, fov } = boats.shot(sea, vehicle);
    cam.position.set(x, y, z);
    cam.lookAt(at.x, at.y, at.z);
    filmed = fov;
  } else if (life.ridingCab) {
    const cab = life.ridingCab;
    cam.position.set(cab.x + 6.8 * Math.sin(cab.yaw), 2.35, cab.z + 6.8 * Math.cos(cab.yaw));
    cam.lookAt(cab.x - 4 * Math.sin(cab.yaw), 1.15, cab.z - 4 * Math.cos(cab.yaw));
  } else if (walker && held()) {
    // Watch the arrest from the right, then walk behind them to the cruiser.
    // On a narrow pavement, from the left.
    const cuffing = life.police.custody === "cuff",
      angles = cuffing ? [1.25, -1.25] : [0.75, -0.75];
    // Cut to the walk once they have turned towards the cruiser.
    if (!cuffing && custodyCut !== "walk" && life.police.scene.t > 0.6) {
      custodyCut = "walk";
      custodyCam = null;
    } else if (cuffing) custodyCut = "";
    const spot = (turn) => ({
      x: walker.x + 3.1 * Math.sin(walker.yaw + turn),
      z: walker.z + 3.1 * Math.cos(walker.yaw + turn),
    });
    const { x, z } =
      [...angles, 2.2, -2.2, 0].map(spot).find((p) => town.walkable(p.x, p.z) && life.police.blockers.every((c) => gap(c, p) > 0.4)) ?? spot(angles[0]);
    const goal = new T.Vector3(x, 1.7, z);
    const time = sky.climate.seconds;
    custodyCam = custodyCam
      ? custodyCam.lerp(goal, 1 - Math.exp(-2.4 * Math.min(0.1, Math.max(0, time - custodyTime))))
      : goal;
    custodyTime = time;
    cam.position.copy(custodyCam);
    cam.lookAt(walker.x, 1.1, walker.z);
  } else if (walker && footThird && life.shift?.meeting) {
    // Both of them in the picture, from the road, over the officer's shoulder.
    const { x, z, yaw } = life.shift.meeting,
      out = yaw + laneSign * (Math.PI / 2 + 0.5) + look;
    cam.position.set(x - 3.5 * Math.sin(out), 1.72 - pitch, z - 3.5 * Math.cos(out));
    cam.lookAt(x, 0.98, z);
  } else if (walker && footThird && life.strangers.meeting) {
    // A chat on the street: side on, both faces in the picture, from whichever
    // side has pavement to stand on.
    const them = life.strangers.meeting,
      mx = (walker.x + them.x) / 2,
      mz = (walker.z + them.z) / 2,
      across = Math.atan2(them.x - walker.x, them.z - walker.z) + Math.PI / 2 + look;
    const side = [1, -1].find((s) => town.walkable(mx + s * 3.2 * Math.sin(across), mz + s * 3.2 * Math.cos(across))) ?? 1;
    cam.position.set(mx + side * 3.2 * Math.sin(across), 1.62 - pitch, mz + side * 3.2 * Math.cos(across));
    cam.lookAt(mx, 1.32, mz);
    // The conversation sits on the right, so they stand a little to the left.
    if (innerWidth >= 1000) cam.translateX(0.75);
  } else if (walker && footThird) {
    const yaw = walker.yaw + look;
    const offset = T.MathUtils.clamp(pitch, -0.6, 0.65);
    let range = 0;
    for (let r = 0.2; r <= 3.7; r += 0.2) {
      if (
        !town.walkable(
          walker.x + r * Math.sin(yaw),
          walker.z + r * Math.cos(yaw),
        )
      )
        break;
      range = r;
    }
    range = Math.max(1, range);
    cam.position.set(
      walker.x + range * Math.sin(yaw),
      Math.max(0.6, 2.02 - offset * 2) + walker.bob * 0.24 + (walker.air ?? 0) * 0.8,
      walker.z + range * Math.cos(yaw),
    );
    cam.rotation.set(offset * 0.65 - 0.21, yaw, 0, "YXZ");
    // Make room for the conversation, so both officers can be seen.
    if (stage === "talk" && innerWidth >= 1000) cam.translateX(range * 0.3);
  } else if (walker) {
    cam.position.set(walker.x, 1.67 + walker.bob + (walker.air ?? 0) - 0.12 * Math.sin(Math.PI * (1 - (walker.land ?? 0))) * (walker.land > 0 ? 1 : 0), walker.z);
    cam.rotation.set(pitch - 0.08, walker.yaw, 0, "YXZ");
  } else if (third && stage === "talk") {
    // Like a film: from in front of the car, with the officer at the window
    // and the cruiser behind. Dragging looks around them.
    const slow = Math.min(1, life.police.scene.t / 25);
    const turn = a + look - laneSign * 0.22;
    cam.position.set(
      vehicle.x - laneSign * 0.8 * cos - (5 - slow * 0.5) * Math.sin(turn),
      Math.max(0.5, 1.75 - pitch * 2),
      vehicle.z + laneSign * 0.8 * sin - (5 - slow * 0.5) * Math.cos(turn),
    );
    // The officer stands left of the middle, next to the conversation.
    const aside = laneSign * (innerWidth < 1000 ? 1.5 : 2.5);
    cam.lookAt(vehicle.x - aside * cos, innerWidth < 1000 ? 0.7 : 1.05, vehicle.z + aside * sin);
  } else if (third) {
    // Ease back during a stop, so the cruisers are in the picture.
    chase += ((life.police.unit && stage !== "talk" ? 1 : 0) - chase) * 0.035;
    // On the water it stays level while the boat bounces.
    const range = 6.5 + chase * 5 + sea.k * 2.1,
      base = sea.boat ? WATER + (sea.y - WATER) * 0.35 + sea.k * 0.35 : sea.y;
    cam.position.set(
      vehicle.x + range * Math.sin(a + look),
      2.45 + chase * 1.35 + base,
      vehicle.z + range * Math.cos(a + look),
    );
    cam.rotation.set(pitch - 0.19 - chase * 0.045, a + look, 0, "YXZ");
    // Duck under the arches.
    if (sea.boat)
      for (const b of bridges) {
        const roof = WATER + 1.3 + Math.max(0, Math.abs(cam.position.z - b.z) - 13) * 0.3;
        if (cam.position.y <= roof) continue;
        cam.rotation.x += Math.min(0.16, (cam.position.y - roof) * 0.1);
        cam.position.y = roof;
      }
  } else {
    cam.position.copy(cabin.root.position);
    cam.rotation.set(
      pitch - 0.035,
      a + look,
      -steer * Math.min(0.028, speed * 0.00045),
      "YXZ",
    );
    cam.rotation.x += sea.pitch * Math.cos(look);
    cam.rotation.z += sea.roll * Math.cos(look);
    cabin.update(Math.round(speed / KM), steer * 0.55);
  }
  if (shake > 0.004 && !walker) {
    const t = performance.now() / 1000;
    cam.position.x += Math.sin(t * 71) * 0.11 * shake;
    cam.position.y += Math.sin(t * 93) * 0.08 * shake;
    cam.rotation.z += Math.sin(t * 57) * 0.02 * shake;
  }
  cam.fov = walker
    ? footThird
      ? 55
      : 74
    : (third ? (stage === "talk" ? 46 : 58) : 74) + Math.min(10, speed * 0.025);
  if (sea.film) cam.fov = filmed;
  const lens = games.shot(cam);
  if (lens) cam.fov = lens;
  if (hall.on) {
    // The start menu has the camera, and the weather that goes with it.
    sky.update(beat, water, pavement);
    paintClouds(sky.climate.seconds, cam.position);
    relight(sky.climate.seconds);
    car.visible = cabin.root.visible = false;
    avatar(null, true, 0);
    hall.shot(cam, beat, start.taken);
  }
  if (import.meta.env.DEV && window.shot) {
    const [x, y, z, u, v, w, fov] = window.shot;
    cam.position.set(x, y, z);
    cam.lookAt(u, v, w);
    if (fov) cam.fov = fov;
  }
  // Up close (in the cabin, or looking out of your own eyes) the camera needs
  // to see things a hand's width away. Behind the car it does not, and a
  // further near plane makes depth far more precise across the whole city.
  cam.near = cabin.root.visible || (walker && !footThird) ? 0.09 : walker ? 0.2 : 0.35;
  cam.updateProjectionMatrix();
  // Below the surface everything fades into green.
  const under = cam.position.y < WATER - 0.12;
  sky.dome.visible = !under;
  water.bed.visible = under;
  scene.background = under ? scene.fog.color : null;
  if (under) {
    scene.fog.color.setRGB(0.012, 0.135, 0.14).multiplyScalar(water.light.value);
    scene.fog.density = 0.088;
  }
  const beams =
    lightsOn ??
    (sky.climate.day < 0.43 ||
      sky.climate.fog > 0.45 ||
      sky.climate.rain > 0.45);
  // Dip the beams for people standing right in front of the car.
  let glare = 620;
  for (const person of [walker, ...life.police.agents]) {
    if (!person) continue;
    const { right, ahead } = relative(vehicle, person);
    if (ahead > 2 && Math.abs(right) < ahead * 0.65 + 1)
      glare = Math.min(glare, Math.max(45, 8 * (ahead - 1.5) ** 1.2));
  }
  glare *= [0.03, 0.55, 1][lampsLeft];
  if (!hall.on) {
    lamp.intensity = beams
      ? lamp.intensity + (glare - lamp.intensity) * 0.12
      : 0;
    water.beam.value.set(vehicle.x, vehicle.z, a, sea.boat ? lamp.intensity / 620 : 0);
    lamp.position.set(vehicle.x - 2.45 * sin, 0.72 + sea.y, vehicle.z - 2.45 * cos);
    lamp.target.position.set(vehicle.x - 14 * sin, sea.y, vehicle.z - 14 * cos);
    // After dark a torch lights the faces during a talk or an arrest.
    const subject = held() ? walker : stage === "talk" && (walker ? footThird : third) && life.police.officers[0];
    if (beams && subject) {
      lamp.intensity = 46;
      lamp.position.copy(cam.position).y += 0.7;
      lamp.target.position.set(subject.x, 1.1, subject.z);
    }
  }
  sky.position(cam.position, !walker && !third, cam.getWorldDirection(facing));
  showQueue();
  town.update(cam.position, renderer.userDataLowPower,sky.climate.hour);
  // City Chase clears the pavements.
  if (cityChase) people.hide();
  else people(cam.position, sky.climate.seconds, hall.on ? null : walker, sky.climate.day * (1 - sky.climate.rain * 0.7), life.spectacle, pursuing() ? { ...vehicle, v: speed / 3.6 } : null, sky.climate.rain);
  roastTags?.(paused || !!sea.film || document.body.classList.contains("film") || document.body.classList.contains("choosing"));
  gps.update(walker || vehicle, nav);
  renderFrame(null,life.police.unit ?? life.shift?.unit);
  life.shift?.draw(walker ?? vehicle, sky.climate.seconds);
}
// The TV helicopter sees the car and the driver from outside, whatever the
// player is looking through.
const target = {
  get x() { return (walker && !life.room ? walker : vehicle).x; },
  get z() { return (walker && !life.room ? walker : vehicle).z; },
  get y() { return walker ? 0 : sea.y; },
  show(on) {
    car.visible = on || !!walker || third || sea.film;
    cabin.root.visible = !car.visible;
    if (walker && !footThird && !life.room) avatar(walker, on, sky.climate.seconds);
  },
};
function frame(now) {
  const dt = Math.min(0.18, (now - last) / 1000);
  last = now;
  if(life.hub.boarding){
    motor?.(0,false,true,false,0);
    if(!life.hub.frame(dt,walker,renderer,sky.climate.seconds)) draw();
    return;
  }
  if (life.flying) {
    motor?.(0, false, true, false, 0);
    life.force.silence();
    life.flightFrame(dt, renderer);
    return;
  }
  if (paused) {
    motor?.(0, false, true, false, 0);
    life.force.silence();
    draw();
    return;
  }
  recovery=Math.max(0,recovery-dt);
  impactTimer=Math.max(0,impactTimer-dt);
  ride.rig.hazards.visible=impactTimer>0 && Math.sin(now*.009)>0;
  water.clock.value += dt;
  sky.update(dt, water, pavement);
  paintClouds(sky.climate.seconds, cam.position);
  relight(sky.climate.seconds);
  const {move, turn, pressed} = keys.sample();
  if (walker && !held() && !life.hub.busy) {
    if (pressed && !walker.manual) act({ mode: move > 0 ? "Walk" : "Back", manual: true });
    walker.steer(move);
  }
  life.update(dt, sky.climate.seconds, speed / KM, sky.climate.day, sky.climate.storm > 0.5);
  games.update(dt, sky.climate.seconds, cam);
  // Every City Chase run starts in a straight car.
  const run = life.chase?.stage;
  if (run === "ready" && chaseStage !== "ready" && damage.dents.length) {
    damage.repair();
    showDamage();
  }
  chaseStage = run;
  const at = walker ?? vehicle;
  map(at, { nav, room: life.shop?.name ?? "", marks: signs() });
  const conditions = life.clock || world.city + "\n" + sky.climate.label;
  if ($("conditions").textContent !== conditions) $("conditions").textContent = conditions;
  if (nav && !nav.foot && (nav.destinationShop || nav.name in places)) {
    lastTrip = nav.name;
    tripAge = 0;
  } else if (!life.police.unit && (tripAge += dt) > 20) lastTrip = "";
  attend(dt);
  shake *= Math.exp(-3.2 * dt);
  weatherwatch(dt);
  if (slew) {
    const rotated={...vehicle,yaw:vehicle.yaw+slew*dt};
    if(!blocked(vehicle,rotated))vehicle.yaw=rotated.yaw;
    else slew=0;
    slew *= Math.exp(-3.6 * dt);
    if (Math.abs(slew) < 0.05) slew = 0;
  }
  // On the rims: slow, shaky and pulling to one side.
  if (life.police.flat && !walker) {
    if (speed > 38 * KM) speed = Math.max(38 * KM, speed - 60 * dt);
    if (speed > 8) shake = Math.max(shake, 0.16);
  }
  let action = "Parked";
  if (walker) pan(dt, turn);
  if (!sea.mode) sea.update(dt, vehicle);
  if (wetTyres && road(vehicle.x, vehicle.z)) {
    wetTyres = false;
    life.ashore(vehicle);
  }
  if (held()) action = "Custody";
  else if (sea.mode && !walker) action = boating(dt, { move, turn });
  else if (walker) {
    const old = walker.steps;
    if (walker.remaining) {
      walker.held += dt;
      walker.sprint = hurried();
      walker.dash = dashing();
      // With a prisoner, as fast as they can go in handcuffs.
      walker.run = walker.jog || walker.sprint || (!!life.shift?.beat.runner && !life.room);
    }
    const result = nav?.foot
      ? followFootpath(walker, nav, dt)
      : walker.update(dt, allowed);
    if (old !== walker.steps && !walker.air) tone(82, 0.13);
    if (walker.fall?.(dt) === "Landed") tone(64, 0.18);

    if (result === "Arrived") {
      const { board } = nav;
      if (!board) say(nav.door ? "F · Enter " + nav.name : "Arrived on foot · " + nav.name);
      pitch = nav.name === "Garage" ? 0.19 : 0;
      look = 0;
      nav = null;
      if (board) {
        perform({ mode: "Enter" });
        return draw();
      }
    } else if (result && walker)
      say(
        result === "Standing"
          ? "Walked " + (walker.steps - walker.startSteps) + " steps"
          : result,
      );
    action = walker.remaining
      ? walker.sprint
        ? "Sprinting"
        : walker.run
        ? "Running"
        : "Walking"
      : "On foot";
    if (result === "Standing" || result === "Arrived") advance();
    else if (
      !nav &&
      walker.remaining === Infinity &&
      conversation.queue.length &&
      walker.steps - walker.startSteps >= 2
    ) {
      walker.stop();
      advance();
    } else if (result) conversation.clear();
  } else {
    const pedal = gears.step(
      {
        forward: move > 0,
        back: move < 0,
        stopped: speed === 0,
        wary: !!life.police.unit,
      },
      dt,
    );
    const back = pedal === "Reverse";
    const input = back ? "Coast" : pedal || "Coast";
    if (speed === 0 && (back || input === "Drive" || input === "Boost")) {
      lookGoal=null;
      look=pitch=0;
    }
    if (nav && (turn || back || input !== "Coast")) {
      nav = null;
      conversation.clear();
      say("Manual driving");
    }
    if (!exit && (back || input !== "Coast")) {
      order = null;
      conversation.clear();
    }
    nitro = Math.max(0, nitro - dt);
    if (games.holding) {
      // On the grid, or with the board open: engine running, wheels still.
      speed = 0;
      motion = null;
      action = "Ready";
    } else if(motion || recovery>0){
      speed=0;
      action="Impact";
      if(motion)skidding(dt);
    }else if (nav) {
      const priorSpeed = speed;
      const oldYaw = vehicle.yaw;
      // A Ara trip yields to a stop and resumes the same route once cleared.
      const limit=nav.limit;
      if(life.police.unit)nav.limit=0;
      // Red lights and stop signs count for Ara as well, unless you are running.
      const room=chased()?Infinity:life.rules.room(vehicle,speed/KM,sky.climate.seconds);
      if(room<Infinity)nav.limit=Math.min(nav.limit??life.police.limit*.443,room<.3?0:Math.sqrt(8*room));
      const before=pose(vehicle),progress=nav.s;
      speed = autopilot(vehicle, nav, speed, dt);
      // Yield without consuming any route distance. Resume once the lane clears.
      const obstruction=(!pursuing()&&life.yieldAtJunction(before,vehicle))||blocked(before,vehicle,pursuing());
      if(obstruction){
        Object.assign(vehicle,before);
        nav.s=progress;
        speed=0;
      }
      nav.limit=limit;
      steer = T.MathUtils.clamp(
        angle(vehicle.yaw - oldYaw) / Math.max(dt, 0.001),
        -1,
        1,
      );
      action = obstruction || (!speed && room<2) ? "Yield" : priorSpeed > speed ? "Brake" : "GPS";
      if (nav.s >= nav.length) {
        const done = nav;
        nav = null;
        if (done.through) {
          steer = 0;
          order = { mode: "Target", mph: (done.limit * 3.6) / KM, elapsed: 0 };
          say("Turn complete");
        } else {
          say(
            done.name.startsWith("Parking")
              ? done.name.replace("Parking", "Parked")
              : "Arrived · " + done.name,
          );
          action = "Parked";
          tone(660, 0.3);
        }
        if(done.name==="Big Ben" && !life.police.unit && !conversation.queue.length){
          gps.show(false);
          lookGoal=[angle(Math.atan2(vehicle.x-90,vehicle.z+30)-heading()),third ? .9 : .8];
        }
        if(done.name==="Airport") {
          gps.show(false);
          say("Terminal 1  ·  F to exit, walk straight to Tickets");
        }
        if (done.destinationShop) life.arrived(done.destinationShop);
        else advance();
        if (done.name === "Garage" && !nav && !walker?.remaining) {
          gps.show(false);
          if (walker) {
            walker.yaw = -Math.PI / 2;
            pitch = 0.09;
          } else look = -Math.PI / 2 - heading();
          say(walker ? "Garage · On foot" : "Parked at garage");
        }
      }
    } else {
      if (speed === 0) reverse = back && !order;
      if (reverse && (order || input === "Drive" || input === "Boost")) {
        speed = Math.max(0, speed - 35 * dt);
        action = "Brake";
      } else if (reverse && back && !exit && input !== "Brake") {
        speed = Math.min(22, speed + 11 * dt);
        action = "Reverse";
      } else if (order) {
        order.elapsed += dt;
        const step = stepVoice(speed, order, dt * (order.mode === "Stop" ? model.stop : model.go), life.police.limit || 55);
        speed = Math.min(step.speed, model.top * KM);
        action = step.action;
        // A queued maneuver follows a short burst, not a run to top speed.
        if (
          order.mode === "Boost" &&
          order.elapsed >= 1.5 &&
          conversation.queue.length
        ) {
          order = {
            mode: "Target",
            mph: speed / KM,
            elapsed: 0,
            reported: true,
          };
          advance();
        } else if (speed === 0 && exit) {
          seat(true);
          if (!walker?.remaining) advance();
        } else if (action === "Stopped") {
          order = null;
          say("Parked · say get out");
          advance();
        } else if (action === "Cruise" && !order.reported) {
          order.reported = true;
          say("Cruising at " + Math.round(speed / KM) + " mph");
          advance();
        }
      } else {
        action = input === "Coast" && !speed ? "Parked" : input;
        speed = T.MathUtils.clamp(
          speed +
            dt *
              (input === "Brake"
                ? -35 * model.stop
                : input === "Boost"
                  ? 32 * model.go * (nitro ? 1.9 : 1)
                  : input === "Drive"
                    ? 18 * model.go * (nitro ? 2.2 : 1)
                    : -7),
          0,
          model.top * KM * (nitro ? 1.2 : 1),
        );
      }
      // A bent car is slower and wants to go its own way. Not in City Chase:
      // the dents stay, the speed does not go.
      if (damage.pace < 1 && !cityChase) speed = Math.min(speed, model.top * KM * damage.pace * damage.pace);
      if (!nav && !walker) {
        const pull =
          (life.police.flat && speed > 8 ? 0.11 * Math.sin(now / 700) : 0) + (speed > 8 && !cityChase ? damage.pull : 0);
        steer += (turn + pull - steer) * (1 - Math.exp(-9 * dt));
        const hot = pursuing();
        if (hot && !reverse) {
          const safe = guard(vehicle, speed, steer, { drivable: road, solid: life.solid, soft: life.soft, grip: model.grip });
          steer = safe.steer;
          speed = Math.max(safe.kmh, speed - 60 * dt);
        }
        const meters = ((speed * dt) / 3.6) * (reverse ? -1 : 1);
        const slices = Math.max(1, Math.ceil(Math.abs(meters)));
        for (let i = 0; i < slices; i++) {
          const delta = meters / slices;
          const yaw =
            vehicle.yaw + (steer * delta * 0.19 * Math.min(1.12, model.grip)) / (1 + (speed / (38 * model.grip)) ** 2);
          const x = vehicle.x - Math.sin(yaw) * delta,
            z = vehicle.z - Math.cos(yaw) * delta;
          const hit=blocked(vehicle,{x,z,yaw},hot);
          if(hit){
            if(drivable(hit.at.x,hit.at.z))Object.assign(vehicle,hit.at);
            if(impact(hit.other,contact(vehicle,hit.other)))action="Impact";
            else if(speed){
              // Slide off along the side of it.
              const {normal}=contact(vehicle,hit.other);
              const off={x:vehicle.x+normal.x*.04,z:vehicle.z+normal.z*.04,yaw:vehicle.yaw};
              off.yaw+=angle(Math.atan2(-normal.x,-normal.z)+Math.sign(angle(vehicle.yaw-Math.atan2(-normal.x,-normal.z))||1)*Math.PI/2-vehicle.yaw)*Math.min(1,dt*(hot?9:5));
              if(drivable(off.x,off.z)&&!blocked(vehicle,off,hot))Object.assign(vehicle,off);
            }
            break;
          }
          const ramp = road(x, z) ? null : slipAt(x, z, 1);
          if (ramp?.along > 13 && speed > 1) {
            Object.assign(vehicle, { x, z, yaw });
            sea.float(vehicle, (speed / 3.6) * (reverse ? -1 : 1));
            action = "Afloat";
            break;
          }
          if (!drivable(x, z) && !hot && sea.dive(vehicle, speed / 3.6, reverse)) break;
          if (!drivable(x, z)) {
            const edge = kerb(vehicle);
            if (impact(null, edge)) action = "Impact";
            else if (speed) {
              // Along the kerb, and the kerb turns the wheels with it.
              const face = Math.atan2(-edge.normal.x, -edge.normal.z) + (reverse ? Math.PI : 0),
                side = Math.sign(angle(vehicle.yaw - face)) || 1;
              const run = face + (side * Math.PI) / 2,
                step = Math.abs(delta) * (reverse ? -1 : 1);
              const to = {
                x: vehicle.x - Math.sin(run) * step + edge.normal.x * 0.02,
                z: vehicle.z - Math.cos(run) * step + edge.normal.z * 0.02,
                yaw: vehicle.yaw + angle(run - vehicle.yaw) * Math.min(1, dt * (hot ? 9 : 4)),
              };
              if (drivable(to.x, to.z) && !blocked(vehicle, to, hot)) Object.assign(vehicle, to);
            } else action = "Parked";
            if (exit && !speed && !motion) seat(true);
            break;
          }
          Object.assign(vehicle, { x, z, yaw });
        }
      }
    }
  }
  motor?.(
    speed,
    action === "Drive" || action === "Boost",
    muted,
    mic.active(),
    walker ? Math.hypot(walker.x - vehicle.x, walker.z - vehicle.z) : 0,
    model.sound,
  );
  const shown = String(walker ? walker.steps : Math.round(speed / KM));
  if ($("speed").textContent !== shown) $("speed").textContent = shown;
  if ($("action").textContent !== action) $("action").textContent = action;
  $("dial").hidden = !!walker && !walker.remaining;
  const ahead = $("ahead"),
    coming = walker || sea.mode || life.room ? null : life.rules.sign;
  if (ahead.className !== (coming ?? "")) ahead.className = coming ?? "";
  ahead.hidden = !coming;
  const { limit } = life.police,
    sign = $("limit");
  sign.hidden = !!walker || !limit || limit > 100 || !!sea.mode;
  if (sign.lastElementChild.textContent !== String(limit)) sign.lastElementChild.textContent = limit;
  sign.classList.toggle("over", !life.police.lenient && Math.round(speed / KM) > limit);
  // How far round the dial goes depends on the car.
  $("dial").style.setProperty("--level", (walker ? walker.progress : Math.min(1, speed / (model.top * KM))).toFixed(3));
  pavement.userData.vehicle.value.set(
    vehicle.x,
    vehicle.z,
    heading(),
    action === "Brake" ? 2.6 : 0.64,
  );
  const unit = life.shift?.unit ?? life.police.unit ?? (life.rescue.van?.active ? life.rescue.van : null);
  ride.rig.beacons?.(!!life.shift?.unit, sky.climate.seconds);
  pavement.userData.beacon.value.set(
    unit?.x ?? 0,
    unit?.z ?? 0,
    sky.climate.seconds,
    unit ? 1.7 : 0,
  );
  wearAndTear(dt);
  roll(sea.mode ? 0 : ((speed * dt) / 3.6) * (reverse ? -1 : 1), steer * (1 - sea.k));
  boats.update(dt, water.clock.value, {
    me: sea.boat && sea.k > 0.4 ? { x: vehicle.x, z: vehicle.z, yaw: vehicle.yaw, speed: sea.speed } : undefined,
    police: life.marine.fleet,
    light: sky.climate.day,
    rough: water.rough.value,
    sinking: sea.mode === "sink",
    unfolding: sea.mode === "turn" || sea.mode === "rise",
    under: cam.position.y < WATER - 0.12 || sea.mode === "sink",
    time: sky.climate.seconds,
  });
  // The council mends a railing once nobody is there to see it.
  if (Math.floor(now / 5000) !== Math.floor((now - dt * 1000) / 5000)) town.quay.mend(vehicle);
  const { light, shine } = ride.rig;
  shine(action);
  light.color.set(action === "Brake" ? 0xffabb0 : 0xff2034);
  light.color.multiplyScalar(action === "Brake" ? 6 : 2.2);
  draw();
  if (!unseen) life.film(dt, sky.climate.seconds, target);
}
if(globalThis.sessionStorage?.getItem("racer-arrival")){
  sessionStorage.removeItem("racer-arrival");
  Object.assign(vehicle,places.Airport,{yaw:region==="uk"?Math.PI:Math.PI/2});
  seat(true);
  Object.assign(walker,{x:gate-3,z:aisle,yaw:Math.PI/2});
  say("Welcome to "+world.city+"  ·  Walk straight out to your car");
} else if (globalThis.sessionStorage?.getItem("racer-landing") || life.escape.stage === "landing" || life.escape.stage === "taxi") {
  try { sessionStorage.removeItem("racer-landing"); } catch {}
  if (life.escape.stage === "landing") {
    const s = slips[0];
    Object.assign(vehicle, { x: s.x + s.out * 28, z: s.z, yaw: s.out < 0 ? -Math.PI / 2 : Math.PI / 2 });
    sea.settle();
    say("Arrived in " + world.city + " · Take the slipway ashore");
  } else {
    seat(true);
    life.placeTaxi({ x: walker.x + 4.5, z: walker.z - 6, yaw: 0 });
    say("Arrived in " + world.city + " · Your brother’s taxi is waiting");
  }
}
renderer.domElement.addEventListener("pointerdown", (e) => {
  if (e.button === 0 && !paused && $("phone").hidden && walker && life.state.gun && !life.room && !life.flying) {
    audio();
    life.shoot();
  }
});
drive(life.garage.current.id, life.garage.paint()[1]);
if (life.garage.gift) say("A gift: your new " + model.name + "  ·  C for your cars");
sky.update(0, water, pavement);
paintClouds(0, vehicle);
relight(0);
// What goes on the little map: where the trip ends, the police, home and
// everywhere with something going on.
function signs() {
  const list = [];
  if (!life.shop) for (const n of games.events.nodes) list.push({ x: n.x, z: n.z, kind: "event" });
  for (const s of games.supplies) if (!s.wait) list.push({ x: s.x, z: s.z, kind: "event" });
  if (!cityChase) list.push({ ...nearestShop(life.doors, walker ?? vehicle, HOME), kind: "home" });
  for (const u of pursuing() ? life.police.units : []) list.push({ x: u.x, z: u.z, kind: "police", keep: true });
  const gate = games.events.active && games.events.run.gates[games.events.run.gate];
  if (gate) list.push({ x: gate.x, z: gate.z, kind: "goal", keep: true });
  else if (nav) list.push({ x: nav.goal.x, z: nav.goal.z, kind: "goal", keep: true });
  return list;
}
const map = chart({ criminal: "#c9283a", police: "#2f74ff", anthropic: "#c8643c", chase: "#d98a00" }[mode] ?? "#0b8a5a");
const hall = lobby(scene, sky, lamp, pavement.userData.beacon.value);
// Who are you today? The city waits behind the menu.
const start = menu({
  look(life) {
    hall.show(life.id, life.car.id, life.paint);
  },
  // Into another life: the page reloads, so keep a picture of the city for
  // the loading screen to blur.
  leaving() {
    try {
      draw();
      const from = renderer.domElement,
        shot = Object.assign(document.createElement("canvas"), { width: 480, height: Math.round((480 * from.height) / from.width) });
      shot.getContext("2d").drawImage(from, 0, 0, shot.width, shot.height);
      sessionStorage.setItem("racer-shot", shot.toDataURL("image/jpeg", 0.72));
    } catch {}
    loading.hidden = false;
    loading.classList.add("live");
    loading.classList.remove("gone");
  },
  opened() {
    paused = true;
    $("banner").hidden = true;
    document.body.classList.add("choosing");
  },
  closed() {
    document.body.classList.remove("choosing");
    hall.hide();
    sky.update(0, water, pavement);
    if (paused) act({ mode: "Resume" });
    audio();
    if (criminal && !life.escape.busy) life.spawnPickup();
  },
});
// Up behind the loading screen: the people, then every shader at once, then
// a couple of frames for whatever only the first frame asks for.
const loading = $("loading");
(async () => {
  await ready;
  hall.prepare(lives.map(({ id, car }) => ({ id, car: car.id })));
  const menuUp = !skipMenu();
  if (menuUp) start.show();
  try {
    last = performance.now() - 16;
    await precompile(renderer, () => frame(performance.now()));
  } catch (e) {
    console.warn("Shaders will compile as they are needed", e);
  }
  last = performance.now();
  renderer.setAnimationLoop(frame);
  if (!menuUp && criminal && !life.escape.busy) life.spawnPickup();
  const next = () => new Promise((go) => requestAnimationFrame(() => go()));
  await next();
  loading.classList.add("live");
  await next().then(next);
  loading.classList.add("gone");
  setTimeout(() => loading.classList.contains("gone") && (loading.hidden = true), 800);
})();
// Development handle for visual and behaviour checks; stripped from builds.
if (import.meta.env.DEV)
  window.game = {
    act, life, games, hall, start, gps, sky, vehicle, sea, ride, town, scene, cam, renderer, damage, lightning, people,
    get motion() { return motion; },
    get walker() {return walker;},
    get nav() { return nav; },
    get speed() { return speed / KM; },
    // Run the game by hand, frame by frame. Only the last frame is drawn.
    step(seconds, rate = 30) {
      renderer.setAnimationLoop(null);
      const frames = Math.max(1, Math.round(seconds * rate));
      for (let i = 1; i <= frames; i++) {
        unseen = i < frames - 2;
        frame(last + 1000 / rate);
      }
      unseen = false;
    },
    play() {
      last = performance.now();
      renderer.setAnimationLoop(frame);
    },
  };
