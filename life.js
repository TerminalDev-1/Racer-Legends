import { laneSign, currency, world } from "./world.js";
import * as T from "three";
import { Patrol, relative } from "./patrol.js";
import { cops } from "./cops.js";
import { CASES, CASE_VALUE, Heist } from "./heist.js";
import { BAR, COURT, DEALER, FLATS, HOME, JEWELER, NEWS, businesses, economy, nearestShop, venue } from "./career.js";
import { angle, bearing, distance, followRoad, places, road as onRoad, streetNodes, snap } from "./navigation.js";
import { footpath } from "./footpath.js";
import { interior } from "./interior.js";
import { jeweler } from "./jeweler.js";
import { apartment } from "./home.js";
import { jackets, wear } from "./pedestrian.js";
import { patrolNearby, traffic } from "./traffic.js";
import { Walker } from "./explore.js";
import { garage } from "./models.js";
import { Marine, RIFLE } from "./marine.js";
import { criminal, save } from "./mode.js";
import { pub, WALLETS } from "./pub.js";
import { flat, LOOT } from "./flat.js";
import { Gunfire } from "./gunfire.js";
import { ballistics } from "./ballistics.js";
import { WATER } from "./river.js";
import { courtroom } from "./courtroom.js";
import { Newsroom } from "./newsroom.js";
import { broadcast } from "./broadcast.js";
import { showroom } from "./showroom.js";
import { carCard } from "./cardesk.js";
import { Rescue } from "./rescue.js";
import { ambulance } from "./ambulance.js";

export function shopRoute(vehicle, target) {
  const style = target.style;
  const curb = { x: target.avenue + target.side * -7.55, z: target.z };
  // Approach along the kerb on the local traffic side, then straighten before stopping.
  const direction = target.side * laneSign;
  const turn = { x: target.avenue, z: snap(target.z - direction * 60) };
  const same = Math.abs(vehicle.x - target.avenue) < 8 &&
    (target.z - vehicle.z) * direction >= 0;
  const nodes = same ? [vehicle] : streetNodes(vehicle, turn);
  const from = nodes.at(-1);
  if (Math.abs(from.z - curb.z) > 24)
    nodes.push({
      x: target.avenue + Math.sign(from.z - curb.z) * laneSign * 2.2,
      z: curb.z + Math.sign(from.z - curb.z) * 19,
    });
  if (Math.abs(from.z - curb.z)>12)
    nodes.push({x:curb.x,z:curb.z-direction*6});
  const plan = followRoad(venue(style).name, [...nodes, curb]);
  plan.destinationShop = target;
  return plan;
}

import {terminal} from "./terminal.js";
export function cityLife(scene, town, vehicle, api) {
  const $ = (id) => document.getElementById(id);
  const trafficSim = traffic(scene, town.shops);
  let storage;
  try {
    storage = save;
  } catch {}
  const ledger = economy(storage),
    state = ledger.state,
    cars = garage(ledger);
  // ---- The news ----------------------------------------------------------------
  let snap = null; // a story that still needs its picture
  const news = new Newsroom((name, data) => {
    if (name === "story") {
      if (data.kind !== "trial" && !data.at) snap = { story: data, t: data.kind === "dive" ? 0.55 : 0.2 };
      $("gps").classList.add("unread");
    } else if (name === "over") api.quiet("anchor");
    if (name !== "over" && watching) read();
    os.change?.();
  }, storage);
  const os = {}; // whoever shows the headlines
  const report = (kind, data) => news.report(kind, data, api.time());
  const tv = broadcast({ renderer: api.renderer, scene, news, info: { clock: api.time, weather: api.weather, forecast: api.forecast }, reveal: (at) => town.update(at, false, api.hour()) });
  town.screen.map = tv.texture;
  let watching = false,
    onTv = false;
  // The line that is on air, out loud, for whoever is listening.
  function read() {
    const { says, who } = news.program;
    if (says && !police.scene && !api.listening()) api.speak(says, ["anchor0", "anchor1", "anchor2"][who]);
  }
  // Where the helicopter looks, and what it sees.
  function chased() {
    const boat = marine.phase === "chase",
      unit = police.unit;
    if (shop || police.custody || force.room) return null;
    if (boat) return ["Car boat flees police on the " + world.river, "boat"];
    if (unit && police.phase === "chase") return api.walker() ? ["Suspect on the run in " + world.city, "foot"] : ["Police chase through " + world.city, "car"];
    return null;
  }
  // Dispatch runs on the local model and picks from the tactics on offer.
  async function choose(chase){
    const res=await fetch("/api/dispatch",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(chase),signal:AbortSignal.timeout(4000)});
    return (await res.json()).tactic;
  }
  // Everybody who shoots goes through here, and everything they hit.
  const tracers = ballistics(scene);
  const guns = new Gunfire((name, data) => {
    if (name === "shot") {
      tracers.flash(data.from);
      force.sound?.gunshot(data.from);
    } else if (name === "hit") {
      tracers.sparks(data);
      force.sound?.ricochet(data);
    } else if (name === "wall") tracers.sparks(data);
    else if (police.afloat) tracers.plop({ ...data, y: WATER + 0.1 });
  });
  // The river police, and what they know about this driver.
  let story = {}, talked = 0;
  const marine = new Marine((name, data) => {
    if (name === "called") force.cue("river");
    else if (name === "chase") {
      force.cue("boats");
      report("boats");
    }
    else if (name === "bump") {
      api.bumped(data);
      if (data.closing > 3 && (talked -= 1) < 0) {
        talked = 5;
        force.cue("bump");
      }
    } else if (name === "fire") {
      say("They are shooting · Weave or get out of range");
      force.cue("fire");
      report("fire");
    } else if (name === "dead") say("Engine shot out");
    else if (name === "lost") {
      police.cases.book.escapes++;
      police.cases.save();
      police.announce("The river police lost you");
      police.emit("lost", { sea: true });
    } else if (name === "bust") {
      say("Busted on the water");
      report("arrest");
      const { robbed } = story;
      if (robbed) robbed.amount = heist.loot || robbed.amount;
      heist.settle();
      police.seize("Criminal damage and evading police on the river", { robbed, seconds: Math.round((story.seconds ?? 0) + marine.seconds) });
    } else if (name === "ashore") force.cue("ashore");
  });
  // The nearest police car that has just gone past somebody in a mask, out of
  // the traffic or parked with a radar. It leaves its round to give chase.
  function sighted(me, foot) {
    const near = (c) => Math.hypot(c.x - me.x, c.z - me.z) < (foot ? 24 : 34) && (foot || relative(me, c).ahead < 1.5);
    const post = police.posts.find((p) => !p.away && near(p.unit));
    if (post) {
      post.away = true;
      return { ...post.unit };
    }
    const c = trafficSim.cars.find((c) => c.police && !c.motion && !(c.stalled > 0) && near(c));
    if (!c) return null;
    const seen = { x: c.x, z: c.z, yaw: c.yaw, speed: c.speed };
    // Another one takes over the round, on the far side of town.
    const [lo, hi] = c.edge ? [c.edge.start + 40, c.edge.end - 40] : [c.lo, c.hi];
    c.s = lo + ((c.s - lo + (hi - lo) / 2) % (hi - lo));
    return seen;
  }
  const police=new Patrol(ledger,{storage,choose,speedChecks:true,court:true,wanted:criminal,sighted,traffic:()=>[...trafficSim.nearbyCars(),...(rescue.van?[rescue.van]:[])],nearby:p=>patrolNearby(trafficSim.cars,p),walkable:town.walkable,victims:()=>rescue.waiting,aid:v=>rescue.firstAid(v),emit(name,data){
    if(name==="bust"){
      // Caught: the bag goes back, and the police know what was in it.
      if(police.robbed)police.robbed.amount=heist.loot||police.robbed.amount;
      heist.settle();
      // Caught running means standing still, not climbing into the car.
      if(api.walker()){api.interrupt();say("Busted")}
    }
    // With the next call already on its way, the bag is not safe yet.
    if(name==="lost" && heist.response===Infinity)payoff=heist.settle();
    if(name==="bust")report("arrest");
    else if(name==="lost")report("lost",data??{});
    else if(name==="chase")report("chase");
    else if(name==="sentenced")report("trial",data);
    force.cue(name,data);
  }});
  const force=cops(scene,police,{...api,
    ambulance:()=>rescue.van,
    marine:()=>marine,
    courtroom:()=>roomFor(COURT),
    // Nobody came out, so the officers go in.
    storm(){leave();say("Police are inside")},
    jailed({start}){api.setWalker(new Walker(start.x,start.z,start.yaw),false)},
    facts:()=>({
      trip:api.trip(),
      hour:api.hour(),
      job:state.job===null?"":businesses[state.job].role,
      places:[...Object.keys(places),...businesses.map(b=>b.name)],
      roles:businesses.map(b=>b.role),
    }),
  });
  // Whoever is hurt in a crash, and the ambulance that comes for them.
  const rescue=new Rescue({
    walk:(...args)=>police.walk(...args),
    cars:()=>[...trafficSim.nearbyCars(),...police.streetCars],
    player:()=>({car:vehicle,walker:shop?null:api.walker(),still:(api.walker()?!api.walker().remaining:api.stopped()) && !shop && !police.custody}),
    walkable:town.walkable,
    emit(name,data){
      if(name==="examine"){
        const line=data.closing>=14?"That was a big one. Any pain in your neck or back? No? Alright, you're good to go.":"Let me have a look at you. No cuts, good pulse. You're alright.";
        api.say("Paramedic · "+(data.closing>=14?"No serious injuries":"You're alright"));
        // Never over the officer at the other window.
        if(!police.scene)api.speak(line,"medic");
      }else if(name==="rant"){
        const line=rants[rant++%rants.length];
        api.say("Driver: “"+line+"”");
        if(!police.scene)api.speak(line,"driver");
      }else{
        if(name==="ambulance")report("crash");
        force.cue(name,data);
      }
    },
  });
  // Taken in turn, so nobody says the same thing twice in a row.
  const rants=[
    "Are you blind, mate? Look at my car!",
    "What was that? Did you even see me?",
    "I only bought this last month! You're paying for it!",
    "I want your insurance. And don't you dare drive off!",
    "Where did you learn to drive, a dodgem track?",
    "Brilliant. Absolutely brilliant. I'm late for work now!",
  ];
  let rant=0;
  const drawRescue=ambulance(scene,rescue);
  let lastEvent="",storming=false;
  const { say } = api;
  let room,
    shop,
    outside,
    near,
    fade = null, // a moment in the dark: the elevator, or a night's sleep
    fleeing = false, // sprinting for the exit by itself
    payoff = 0,
    alarm = null,
    progress = 0,
    wanted = -1,
    patrol = false;
  wear(state.jacket);
  // Rooms are built the first time somebody walks in.
  const rooms = {};
  const roomFor = (style) => {
    const [kind, build] = {
      [HOME]: ["home", () => apartment(tv.texture)],
      [JEWELER]: ["jeweler", jeweler],
      [DEALER]: ["showroom", () => showroom(cars)],
      [COURT]: ["court", courtroom],
      [BAR]: ["pub", pub],
      [FLATS]: ["flat", flat],
      [NEWS]: ["studio", () => tv.room],
    }[style] ?? ["shop", interior];
    return (rooms[kind] ??= build());
  };
  function leave() {
    if (!shop) return;
    heist.interrupt();
    const w = outside;
    // Step out facing the street.
    w.yaw = (-shop.side * Math.PI) / 2;
    shop = null;
    $("orderDesk").hidden = true;
    closeCar();
    progress = 0;
    wanted = -1;
    api.setWalker(w);
    say("Back on the street");
  }
  // ---- Cars -------------------------------------------------------------------
  function closeCar() {
    if ($("carDesk").hidden) return;
    $("carDesk").hidden = true;
    rooms.showroom?.refresh();
  }
  // Paint, buy or collect the car somebody is standing next to.
  function lookAt(model) {
    const desk = $("carDesk"),
      close = Object.assign(document.createElement("button"), { className: "carClose", textContent: "×" });
    close.setAttribute("aria-label", "Close");
    close.onclick = closeCar;
    api.walker()?.stop();
    let tint = null;
    desk.replaceChildren(
      close,
      carCard(model, cars, {
        cash: state.cash,
        here: true,
        buy(id) {
          if (!cars.buy(id)) return;
          if (tint !== null) cars.color(id, tint);
          force.sound?.register();
          collect("It’s yours");
        },
        take(id) {
          if (cars.take(id)) collect("Keys are in it");
        },
        color(id, i) {
          if (cars.owns(id)) {
            cars.color(id, i);
            if (cars.current.id === id) api.changeCar();
            lookAt(model);
          } else {
            tint = i;
            [...desk.querySelectorAll(".carColors button")].forEach((b, k) => b.classList.toggle("on", k === i));
          }
          rooms.showroom.paint(id, model.colors[i][1]);
        },
      }),
    );
    desk.hidden = false;
  }
  // The car waits at the kerb outside, with the engine running.
  function collect(line) {
    const { side, avenue, z } = shop,
      way = side * laneSign;
    closeCar();
    dim(cars.current.name, line, 1.7, () => {
      leave();
      api.changeCar({ x: avenue + side * -7.4, z, yaw: way > 0 ? Math.PI : 0 });
      api.seatCar();
      say(cars.current.name + " · " + cars.current.top + " mph");
    });
  }
  // From the phone: one of your own cars is brought round.
  function swap(id) {
    if (id === state.drives) return true;
    const no = police.afloat ? "Drive ashore first" : police.unit || marine.phase || heist.hot || police.custody ? "Not with the police after you" : shop ? "Step outside first" : !api.canSwap() ? "Stop the car first" : "";
    if (no) return say(no), false;
    if (!cars.take(id)) return false;
    api.changeCar();
    say(cars.current.name + " · brought round for you");
    return true;
  }
  // Dark for a moment. `then` runs while nobody can see it.
  function dim(title, detail, seconds, then, after) {
    force.blackout(title, detail);
    fade = { t: 0, seconds, then, after };
  }

  // ---- Robbery --------------------------------------------------------------
  const beacon = new T.Mesh(
    new T.BoxGeometry(0.24, 0.34, 0.5),
    new T.MeshBasicMaterial({ color: 0x300806 }),
  );
  beacon.visible = false;
  scene.add(beacon);
  const pleas = [
    "Okay, okay! Take it, just take it!",
    "Please, don't hurt me! The register's open!",
    "It's yours! I don't get paid enough for this!",
  ];
  const wallets = [
    "Alright, alright! Take it! Just don't hurt anybody!",
    "That's my rent, you absolute… fine. Fine! Here!",
    "There's nothing in it but a bus pass and my lunch money!",
  ];
  let plea = 0;
  const heist = new Heist((name, data) => {
    const w = api.walker();
    if (name === "holdup") {
      w.stop();
      w.yaw = 0;
      w.pose = "bagging";
      force.sound?.register();
      const line = pleas[plea++ % pleas.length];
      say("Clerk: “" + line + "”");
      api.speak(line, "clerk");
      if (state.job === data.style) ledger.cancel();
    } else if (name === "swing") {
      w.stop();
      w.yaw = w.x < 0 ? Math.PI / 2 : -Math.PI / 2;
      w.pose = "smash";
      if (state.job === JEWELER) ledger.cancel();
    } else if (name === "glass") {
      room.open(data);
      force.sound?.glass();
      w.pose = "";
      say("+" + currency + CASE_VALUE + " in the bag");
    } else if (name === "alarm") {
      heist.repeat = police.alarm();
      report("robbery", { name: venue(data.style).name });
      if (w) w.pose = "";
      alarm?.();
      alarm = force.sound?.alarm(() => (shop === data ? null : data));
      beacon.position.set(data.x - data.side * 0.62, 4.55, data.z);
      if (shop && shop.style !== JEWELER && shop.style !== BAR) bolt();
    } else if (name === "lock") {
      w.stop();
      w.yaw = (data.side * Math.PI) / 2;
      w.pose = "bagging";
      force.sound?.lock?.();
      say("Picking the lock · Stay still");
    } else if (name === "open") {
      w.pose = "";
      force.sound?.door?.(data);
      enter(data);
    } else if (name === "tipped") {
      heist.repeat = police.alarm();
      report("burglary", { name: venue(data.style).name });
    } else if (name === "reach") {
      w.stop();
      w.pose = "bagging";
      if (data.name === "a wallet") {
        const line = wallets[plea++ % wallets.length];
        api.say("“" + line + "”");
        api.speak(line, "driver");
      }
    } else if (name === "taken") {
      w.pose = "";
      room.open(data.index);
      force.sound?.register();
      say("+" + currency + data.value + " · " + data.name[0].toUpperCase() + data.name.slice(1));
    } else if (name === "cleared") bolt();
    else if (name === "raid" && police.afloat) {
      story.robbed = { ...data, amount: heist.loot };
      marine.call(1);
    } else if (name === "raid") police.raid({ ...data, amount: heist.loot }, shop ? outside : w, data.recognized);
  });
  // The alarm is ringing: run for the door and on to the car. Any movement key
  // takes over.
  function bolt() {
    fleeing = true;
    api.walker().start({ sprint: true });
    say("Alarm! Run!");
  }
  function crime() {
    if (api.paused() || fade) return;
    if (police.custody === "jail") {
      if (police.postBail()) return;
      return say("Bail is " + currency + police.bail + " · You have " + currency + state.cash);
    }
    if (!shop && criminal && near?.style === FLATS) return void heist.pick(near);
    if (!shop || police.custody) return;
    const spot = room.spot(api.walker());
    $("orderDesk").hidden = true;
    if (spot?.id === "case") heist.smash(shop, spot.index);
    else if (spot?.id === "take") heist.take(shop, spot.index, spot.item);
    else if (spot?.id === "counter" && !heist.register(shop) && !heist.busy)
      say(shop.style === JEWELER ? "The money is in the display cases" : "The register is empty");
  }

  // ---- Home and jail --------------------------------------------------------
  function sleep(bed, title, then) {
    const w = api.walker();
    w.stop();
    w.pose = "asleep";
    w.bed = bed;
    dim(title, "", 2.9, then, () => (w.pose = ""));
  }
  function walkTo(target) {
    const w = api.walker();
    const dest = { x: target.x + target.side * 1.3, z: target.z };
    const { name } = venue(target.style);
    w.stop();
    const plan = footpath(w, name, api.allowed, dest);
    if (plan) {
      plan.door = target;
      api.route(plan);
      w.startSteps = w.steps;
      w.start({ run: true });
      say("On foot · " + name);
    } else
      say(
        distance(w, dest) < 3
          ? "Press F to enter"
          : "No clear path to the door",
      );
  }
  function travel(style, close) {
    if (api.paused()) return say("Resume to travel");
    if (police.afloat) return say("Take a slipway ashore first");
    if (shop?.style === style) return say(style === HOME ? "You are home" : style > HOME ? "You are inside" : "Walk up to the counter");
    leave();
    api.interrupt();
    const w = api.walker();
    const target = nearestShop(town.shops, close ?? w ?? vehicle, style);
    if (!target) return say("No open location");
    if (w || (distance(vehicle, target) < 34 && api.stopped())) {
      if (!w) api.exitCar();
      walkTo(target);
    } else {
      const plan = shopRoute(vehicle, target);
      api.route(plan);
      say("Driving to " + plan.name);
    }
  }
  function accept(style, close) {
    ledger.accept(style);
    progress = 0;
    wanted = -1;
    $("orderDesk").hidden = true;
    travel(style, close);
  }
  function work() {
    if (!shop || api.paused()) return;
    const b = businesses[shop.style];
    if (heist.closed(shop)) return say("You robbed this place. Nobody here will work with you");
    if (state.job !== shop.style) {
      if (state.job !== null)
        return say("Finish or leave your current job first");
      ledger.accept(shop.style);
    }
    api.walker().stop();
    const panel = $("orderDesk");
    panel.hidden = false;
    if (wanted < 0) wanted = Math.floor(Math.random() * 3);
    $("request").textContent =
      b.role + " · " + (progress + 1) + "/3  ·  " + b.items[wanted];
    $("choices").replaceChildren();
    b.items.forEach((item, index) => {
      const btn = document.createElement("button");
      btn.textContent = item;
      btn.onclick = () => {
        if (api.paused() || !shop || panel.hidden || shop.style !== state.job)
          return;
        if (index !== wanted) {
          say("Check the order and try again");
          return;
        }
        if (++progress === 3) {
          ledger.finish(shop.style);
          panel.hidden = true;
          progress = 0;
          wanted = -1;
          say("Shift complete · +" + currency + b.pay);
        } else {
          wanted = (wanted + 1 + Math.floor(Math.random() * 2)) % 3;
          say("Order filled");
          work();
        }
      };
      $("choices").append(btn);
    });
  }
  function enter(target) {
    api.interrupt();
    const step = () => {
      shop = target;
      outside = api.walker();
      room = roomFor(shop.style);
      room.enter(shop, heist.broken(shop));
      const { x, z, yaw } = room.start ?? { x: 0, z: 3.15, yaw: 0 };
      api.setWalker(new Walker(x, z, yaw));
      outside.stop();
    };
    if (target.style !== HOME) {
      step();
      return say(venue(shop.style).name + (shop.style === JEWELER ? " · X beside a case" : shop.style > HOME ? room.welcome ?? "" :(criminal ? " · F robs the till" + (shop.style === BAR ? " or a wallet" : "") : " · Approach the counter")));
    }
    // Twelve floors up.
    dim("Bayview Apartments", "12th floor", 1.5, () => {
      step();
      force.sound?.ding();
      say("Home · Apartment 12B");
    });
  }
  // Whoever a bullet can find.
  function targets(sea) {
    const list = [];
    if (sea.boat)
      list.push({ x: vehicle.x, z: vehicle.z, r: 1.7, team: "player", hit({ x, z, nx, nz, power }) {
        marine.struck(power);
        api.bumped({ closing: 3.2, at: { x, z }, normal: { x: nx, z: nz }, quiet: true });
      } });
    return list;
  }
  const hub=terminal(scene,ledger,()=>!!(police.unit || heist.hot || police.custody),say);
  function interact() {
    if (api.paused() || fade || heist.busy) return;
    const w = api.walker();
    if (police.custody === "jail") {
      const { room: cell } = force;
      if (cell.spot(w)) sleep(cell.bed, "Lights out", () => police.sleepIn());
      return;
    }
    if (police.custody) return;
    if (shop) {
      const spot = room.spot(w)?.id;
      // In a mask, every counter is there to be robbed.
      if (spot === "take" || (criminal && ((spot === "counter" && !heist.emptied(shop) && businesses[shop.style].till) || (spot === "case" && !heist.broken(shop).includes(room.spot(w).index))))) crime();
      else if (criminal && spot === "counter") leave();
      else if (spot === "counter") work();
      else if (spot === "tv") say((onTv = room.tv()) ? "TV on · RLN News" : "TV off");
      else if (spot === "wardrobe") {
        state.jacket = (state.jacket + 1) % jackets.length;
        ledger.save();
        wear(state.jacket);
        say("Jacket · " + jackets[state.jacket][0]);
      } else if (spot === "bed") {
        if (heist.hot || police.unit) return say("Not with the police after you");
        sleep(room.bed, "Good night", () => {
          api.setHour(8);
          say("Good morning");
        });
      } else if (spot === "car") {
        if ($("carDesk").hidden) lookAt(room.spot(w).model);
        else closeCar();
      } else if (spot === "surrender") {
        if (!police.docket.count) return say("You have no open charges");
        if (heist.hot || police.unit || marine.phase) return say("Not with the police after you");
        leave();
        api.interrupt();
        police.surrender();
      } else if (shop.style < HOME || spot === "door") leave();
    } else if (hub.interact(w)) return;
    else if (near?.style === FLATS) criminal ? crime() : say(venue(FLATS).name + " · Residents only");
    else if (near && w) enter(near);
    else if (!w) api.exitCar();
    else say("Move closer to a door");
  }
  $("interact").onclick = interact;
  $("crime").onclick = crime;
  $("leaveRoom").onclick = () => {
    if (!api.paused()) leave();
  };
  $("endOrder").onclick = () => {
    $("orderDesk").hidden = true;
  };
  return {
    state,police,force,hub,garage:cars,marine,guns,news,tv,os,report,
    // Pictures for the papers, taken from the frame that was just drawn.
    film(dt, time, target) {
      if (snap && (snap.t -= dt) < 0) {
        tv.photograph(snap.story, api.renderer.domElement);
        snap = null;
        os.change?.();
      }
      const on = $("phone").hidden || $("news").hidden ? 0 : 1,
        was = watching;
      watching = !!on || (!!shop && (shop.style === NEWS || (shop.style === HOME && onTv)));
      if (watching && !was) read();
      else if (was && !watching) api.quiet("anchor");
      const me = api.walker() ?? vehicle,
        wall = town.shops.find((s) => s.style === NEWS),
        near = !shop && !force.room && wall && distance(me, wall) < 260;
      tv.update(dt, time, watching ? 15 : near ? 8 : 0, target);
    },
    // Straight through the railing: always a fine, and always the boats.
    breakout() {
      story = police.overboard();
      police.afloat = true;
      police.announce("Criminal damage" + police.charge(80, "Criminal damage, railing"));
      report("dive");
      marine.call(4);
    },
    // Tyres on the road again after the water.
    ashore(car) {
      police.afloat = false;
      if (!marine.phase) return;
      const seconds = Math.round((story.seconds ?? 0) + marine.seconds);
      marine.stand("ashore");
      police.landed(car, { robbed: story.robbed, seconds });
    },
    jobs(from){
      const pos=from??(shop?outside:api.walker()??vehicle);
      return businesses.map((b,style)=>({...b,style,meters:Math.round(distance(pos,nearestShop(town.shops,pos,style)))})).sort((a,b)=>a.meters-b.meters);
    },
    travel,
    swap,
    // What there is to take around town, the closest one of each kind.
    scores(from) {
      const pos = from ?? (shop ? outside : api.walker() ?? vehicle);
      const worth = (style) => (style === JEWELER ? CASES * CASE_VALUE : style === FLATS ? LOOT.reduce((n, i) => n + i.value, 0) : style === BAR ? businesses[BAR].till + WALLETS.reduce((n, i) => n + i.value, 0) : businesses[style].till);
      return [FLATS, JEWELER, ...businesses.map((_, i) => i).filter((i) => i !== JEWELER)]
        .map((style) => ({ style, name: venue(style).name, worth: worth(style), shop: nearestShop(town.shops, pos, style) }))
        .filter((s) => s.shop)
        .map((s) => ({ ...s, meters: Math.round(distance(pos, s.shop)), closed: heist.closed(s.shop) }))
        .sort((a, b) => b.worth - a.worth);
    },
    paint(id, i) {
      cars.color(id, i);
      if (id === state.drives) api.changeCar();
      rooms.showroom?.refresh();
    },
    accept,
    interact,
    crime,
    leave,
    heist,
    // The player picked up the controls again.
    takeover() {
      fleeing = false;
    },
    doors: town.shops,
    get hot() {
      return heist.hot;
    },
    // Everything said out loud that is not a driving command.
    hear(text) {
      if (force.hear(text)) return true;
      const t = text.toLowerCase();
      if (
        shop && shop.style < HOME &&
        /\b(?:rob(?:bery)?|stick ?up|hold ?up|hands up|smash|empty the (?:register|till)|(?:give me|hand over|gimme) (?:all )?(?:the|your|of the) (?:money|cash))\b/.test(t)
      ) {
        crime();
        return true;
      }
      if (police.custody === "jail") {
        if (/\bbail\b/.test(t)) crime();
        else if (!fade && /\b(?:sleep|nap|bed)\b/.test(t)) sleep(force.room.bed, "Lights out", () => police.sleepIn());
        else return false;
        return true;
      }
      return false;
    },
    reset() {
      heist.reset();
      marine.reset();
      guns.reset();
      police.afloat = false;
      story = {};
      rescue.reset();
      trafficSim.recover();
      fleeing = false;
      fade = null;
      payoff = 0;
    },
    cancel() {
      ledger.cancel();
      progress = 0;
      wanted = -1;
      $("orderDesk").hidden = true;
    },
    // Whatever the wallet can cover. Nobody gets stuck with a broken car.
    repair(cost) {
      const paid = Math.min(state.cash, cost);
      if (paid) ledger.pay("Garage repair", paid);
      return paid;
    },
    get shop() {
      return shop;
    },
    get patrol() {
      return patrol;
    },
    rescue,
    get cars() {
      return trafficSim.cars;
    },
    get drivers() {
      return trafficSim.drivers;
    },
    // What passers-by stop and look at.
    get spectacle() {
      return police.wreck ?? rescue.victims.find((v) => v.stage !== "aboard")?.car ?? null;
    },
    paintOf: trafficSim.paintOf,
    contact: trafficSim.contact,
    yieldAtJunction: trafficSim.yieldAtJunction,
    arrived(target) {
      api.exitCar();
      walkTo(target);
    },
    // The clock at the top of the screen. Time passes faster in a cell.
    get clock() {
      if (police.custody !== "jail") return "";
      const hour = police.jailHour,
        two = (n) => String(Math.floor(n)).padStart(2, "0");
      return two(hour) + ":" + two(Math.floor((hour % 1) * 4) * 15) + "  ·  Cell block A";
    },
    // Where the player is when not on the street: a shop, home, the
    // interrogation room or a cell.
    get room() {
      return force.room ?? (shop ? room : null);
    },
    draw(cam, third, time, pitch, look) {
      const { room } = this,
        { day, warm, hour } = api.light();
      const jailed = police.custody === "jail" || police.custody === "free";
      room.draw(api.walker(), cam, third, time, pitch, look, {
        day,
        warmth: warm,
        hour: jailed ? police.jailHour : hour,
        served: jailed ? police.served : 0,
        jacket: state.jacket,
        alarm: heist.alarm === shop && !!shop,
        scared: !!shop && heist.shop === shop && (heist.busy || heist.hot || !!heist.alarm),
        bagging: heist.stage === "bagging" && heist.shop === shop ? heist.t / 2.8 : 0,
        taking: heist.stage === "taking" ? { index: heist.case, t: heist.t } : null,
      });
      return room.scene;
    },
    update(dt, time, mph, day, twister) {
      let w = api.walker();
      if (fade) {
        w?.stop();
        const before = fade.t;
        fade.t += dt;
        if (before <= 0.95 && fade.t > 0.95) fade.then?.();
        if (fade && fade.t > fade.seconds) {
          const { after } = fade;
          fade = null;
          after?.();
          if (police.custody !== "free") force.blackout();
        }
        w = api.walker();
      }
      // Grabbing the money and walking away from it do not mix.
      if (heist.busy && w) {
        if (w.remaining) heist.interrupt();
        w.swing = heist.t / 0.75;
      }
      heist.update(dt);
      if (heist.repeat && heist.response !== Infinity && police.nearby(shop ? outside : w ?? vehicle))
        heist.dispatch(true);
      if (shop && heist.hot && !fade) {
        if (fleeing) {
          // Around the tables first, then straight for the door.
          const goal = Math.abs(w.x) > 0.8 && w.z < 0.1 ? { x: 0, z: 0.3 } : { x: 0, z: 5.2 };
          w.yaw += angle(bearing(w, goal) - w.yaw) * Math.min(1, dt * 9);
          if (!w.remaining) fleeing = false;
        }
        if (w.z > 4.2 && Math.abs(w.x) < 1.3) {
          const onward = fleeing;
          fleeing = false;
          leave();
          if (onward) api.board();
          w = api.walker();
        }
      }
      if (!heist.alarm && alarm) {
        alarm();
        alarm = null;
      }
      beacon.visible = !!heist.alarm;
      beacon.material.color.setRGB(...(Math.sin(time * 11) > 0 ? [6, 0.4, 0.2] : [0.25, 0.03, 0.02]));
      const sea = api.sea();
      if (sea.mode) police.afloat = true;
      if (twister?.alarm && !storming) report("tornado", { at: twister });
      storming = !!twister?.alarm;
      news.follow(...(chased() ?? [null]));
      news.update(dt);
      $("gps").classList.toggle("live", !!news.live);
      if (sea.boat || !sea.mode) {
        const me = { x: vehicle.x, z: vehicle.z, yaw: vehicle.yaw, v: sea.v };
        const shove = marine.update(dt, me, sea.full);
        for (const b of marine.shooters(me))
          guns.aim(b.id, { x: b.x - Math.sin(b.yaw) * 1.2, y: WATER + 2, z: b.z - Math.cos(b.yaw) * 1.2 }, { x: me.x, y: WATER + 1, z: me.z, vx: sea.v.x, vz: sea.v.z }, RIFLE, dt);
        if (shove) {
          sea.v.x += shove.x;
          sea.v.z += shove.z;
        }
      }
      guns.update(dt, targets(sea), (x, z) => !sea.mode && !town.walkable(x, z) && !onRoad(x, z));
      tracers.update(dt, guns.bullets, !shop && !force.room);
      police.lenient=!!twister?.alive;
      let event=police.update(dt,vehicle,mph,shop?outside:w,shop?(heist.shop===shop&&heist.hot?"robbery":true):false);
      if(payoff){
        ledger.earn("Robbery",payoff);
        event="Got away · +" + currency +payoff;
        police.announce(event);
        payoff=0;
      }
      w=api.walker();
      rescue.update(dt);
      force.update(dt,time,!shop && !force.room);
      drawRescue(dt,time,!shop && !force.room,day);
      // Whoever was hit waits there until the police are done.
      for(const c of trafficSim.nearbyCars())if(c.stalled>0 && police.unit && (police.wreck||police.scene))c.stalled=Math.max(c.stalled,5);
      patrol=trafficSim.update(dt,time,vehicle,shop?null:w,day,police.streetCars,api.onTrafficImpact,!!twister?.alarm,rescue);
      if(event){say(event);lastEvent=event}
      const alert=$("patrolAlert"),jailed=police.custody==="jail";
      const left=jailed?police.scene.nights-police.served:0;
      const message=jailed?left+(left===1?" night left":" nights left"):marine.instruction||police.instruction||heist.instruction+(heist.response<Infinity && !(shop && (shop.style===JEWELER || shop.style===BAR || shop.style===FLATS) && !fleeing)?(w?" · Get to your car":" · Drive"):"");
      alert.classList.toggle("countdown",heist.response<Infinity && !police.instruction);
      if(heist.response<Infinity)alert.style.setProperty("--remaining", (100*heist.response/heist.delay)+"%");
      if(alert.textContent!==message)alert.textContent=message;
      alert.hidden=!message;
      // Clear an old police notice once its message has run out.
      if(lastEvent && !message){
        const route=api.heading();
        if($("notice").textContent===lastEvent)say(route?"Driving to "+route:w?"On foot":"Free drive");
        lastEvent="";
      }
      document.body.classList.toggle("pursuit",(!!police.unit || marine.phase==="chase") && !force.room);
      near = null;
      let hint = "",
        offer = "";
      if (jailed) {
        hint = force.room.spot(w)?.hint ?? "";
        offer = "Post bail · " + currency + police.bail;
      } else if (shop) {
        const spot = room.spot(w);
        const b = businesses[shop.style];
        if (spot?.id !== "car") closeCar();
        if (spot?.id === "take") hint = spot.offer + " · " + currency + spot.item.value;
        else if (criminal && spot?.id === "counter" && b.till && !heist.emptied(shop)) hint = "Rob the register · " + currency + b.till;
        else if (criminal && spot?.id === "case" && !heist.broken(shop).includes(spot.index)) hint = "Smash the case · " + currency + CASE_VALUE;
        else if (criminal && shop.style < HOME) hint = "Leave " + b.name;
        else if (shop.style >= HOME) hint = $("carDesk").hidden ? spot?.hint ?? "" : "";
        else if (spot?.id === "counter" && !heist.closed(shop)) {
          hint = "Work · " + b.role + " · " + currency + b.pay;
          if (b.till) offer = "Rob the register";
        } else {
          hint = "Leave " + b.name;
          if (spot?.id === "case" && !heist.broken(shop).includes(spot.index)) offer = "Smash the case";
        }
        if (spot?.id !== "counter") $("orderDesk").hidden = true;
      } else if (w && !police.scene) {
        const n = nearestShop(town.shops, w);
        if (n && distance(n, w) < 5) {
          near = n;
          hint = n.style === FLATS ? (criminal ? "Break into " + venue(n.style).name : "") : "Enter " + venue(n.style).name;
        }
      }
      hub.update(w??vehicle,dt,heist.clock);
      if(!shop && !police.scene && hub.spot(w)) hint=hub.spot(w);
      if (heist.busy || fade || fleeing) hint = offer = "";
      const illegal = $("crime");
      illegal.hidden = !offer || !$("orderDesk").hidden || !$("phone").hidden;
      if (offer && illegal.textContent !== "X · " + offer) illegal.textContent = "X · " + offer;
      illegal.classList.toggle("bail", jailed);
      const button = $("interact");
      button.hidden = !hint || !$("orderDesk").hidden || !$("phone").hidden;
      if (hint && button.textContent !== "F · " + hint)
        button.textContent = "F · " + hint;
      $("leaveRoom").hidden = !shop || !$("carDesk").hidden || heist.busy || !!fade || !$("phone").hidden;
      const status =
        currency +
        state.cash +
        (heist.loot ? " · Bag " + currency + heist.loot : "") +
        (state.job === null ? "" : " · " + businesses[state.job].role) +
        (!w && patrol && !police.custody ? " · Patrol nearby" : "");
      if ($("cityStatus").textContent !== status)
        $("cityStatus").textContent = status;
    },
  };
}
