import { laneSign, currency, money, region, world, worlds } from "./world.js";
import * as T from "three";
import { Patrol, relative } from "./patrol.js";
import { cops } from "./cops.js";
import { CASES, CASE_VALUE, Heist } from "./heist.js";
import { APPLE, BAR, COURT, DEALER, FLATS, HANGAR, HIDEOUT, HOME, JEWELER, MICROSOFT, NEWS, businesses, economy, nearestShop, venue } from "./career.js";
import { homes, houseById } from "./houses.js";
import { machines, pcCard } from "./computers.js";
import { techStore } from "./techstore.js";
import { openComputer } from "./computer.js";
import { angle, bearing, distance, followRoad, places, road as onRoad, streetNodes, snap as snapRoad } from "./navigation.js";
import { footpath } from "./footpath.js";
import { interior } from "./interior.js";
import { jeweler } from "./jeweler.js";
import { apartment } from "./home.js";
import { jackets, pedestrian, wear } from "./pedestrian.js";
import { patrolNearby, traffic } from "./traffic.js";
import { Walker } from "./explore.js";
import { garage, hired } from "./models.js";
import { chat, fist, stealable } from "./street.js";
import { strangers } from "./strangers.js";
import { speechOrder } from "./speech.js";
import { Marine, RIFLE } from "./marine.js";
import { anthropic, criminal, onDuty, cityChase, save } from "./mode.js";
import { CityChase } from "./citychase.js";
import { duty as policeWork } from "./duty.js";
import { pub, WALLETS } from "./pub.js";
import { flat, LOOT } from "./flat.js";
import { Gunfire } from "./gunfire.js";
import { ballistics } from "./ballistics.js";
import { EAST, NORTH, SOUTH, WATER, WEST } from "./river.js";
import { courtroom } from "./courtroom.js";
import { Newsroom } from "./newsroom.js";
import { broadcast } from "./broadcast.js";
import { showroom } from "./showroom.js";
import { carCard } from "./cardesk.js";
import { Rescue } from "./rescue.js";
import { RoadRules } from "./rules.js";
import { DOORS, Summons } from "./summons.js";
import { ambulance } from "./ambulance.js";
import { Escape, PICKUP_ARRIVAL } from "./escape.js";
import { alleys, vanAt } from "./alley.js";
import { hangar } from "./hangar.js";
import { hideout } from "./hideout.js";
import { passage } from "./passage.js";
import { makeCar } from "./car.js";

export function shopRoute(vehicle, target) {
  const style = target.style;
  const curb = { x: target.avenue + target.side * -7.55, z: target.z };
  // Approach along the kerb on the local traffic side, then straighten before stopping.
  const direction = target.side * laneSign;
  const turn = { x: target.avenue, z: snapRoad(target.z - direction * 60) };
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
  const plan = followRoad(target.house ? houseById(target.house).address : venue(style).name, [...nodes, curb]);
  plan.destinationShop = target;
  return plan;
}

import {terminal} from "./terminal.js";
export function cityLife(scene, town, vehicle, api) {
  const $ = (id) => document.getElementById(id);
  // City Chase clears the streets: only police cars are on the road.
  const trafficSim = traffic(scene, { civilians: !cityChase });
  let storage;
  try {
    storage = save;
  } catch {}
  const ledger = economy(storage),
    state = ledger.state,
    cars = garage(ledger, onDuty, cityChase),
    houses = homes(ledger),
    pcs = machines(ledger);
  // The door of the house you live in, in Kingston; elsewhere the apartment.
  const homeDoor = () => (region === "uk" ? town.shops.find((s) => s.house && s.house === state.home) : undefined);
  const doorName = (s) => (s.house ? houseById(s.house).address : venue(s.style).name);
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
    if (shift?.chase) return ["Police chase through " + world.city, "car"];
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
  // City Chase keeps its own score, and hears how each chase ends.
  let chaseRun=null;
  const police=new Patrol(ledger,{storage,choose,speedChecks:!onDuty&&!cityChase,court:!onDuty&&!cityChase,wanted:criminal||cityChase,arcade:cityChase,bikes:cityChase,sighted,armed:()=>!!state.gun,crashDelay:60,traffic:()=>[...trafficSim.nearbyCars(),...(rescue.van?[rescue.van]:[])],nearby:p=>patrolNearby(trafficSim.cars,p),walkable:town.walkable,victims:()=>rescue.waiting,aid:v=>rescue.firstAid(v),emit(name,data){
    if(name==="bust"){
      // Caught: the bag goes back, and the police know what was in it.
      if(police.robbed)police.robbed.amount=heist.loot||police.robbed.amount;
      heist.settle();
      escape.abort();
      // Caught running means standing still, not climbing into the car.
      if(api.walker()){api.interrupt();say("Busted")}
    }
    // With the next call already on its way, the bag is not safe yet.
    if(name==="lost" && heist.response===Infinity)payoff=heist.settle();
    if(name==="lost" && data?.ambushed)escape.settled();
    if(!onDuty && !cityChase && (name==="chase" || name==="bust"))escape.tempt();
    const run=chaseRun?.hear(name);
    if(run){police.announce(run);say(run);}
    if(name==="bust")report("arrest");
    else if(name==="lost")report("lost",data??{});
    else if(name==="chase")report("chase");
    else if(name==="sentenced")report("trial",data);
    force.cue(name,data);
  }});
  if(cityChase)chaseRun=new CityChase(police,storage);
  // ---- Traffic court ---------------------------------------------------------------
  // Tickets lead to a hearing, and a missed hearing to a warrant.
  const rules=new RoadRules(), court=venue(COURT).name, clockAt=(h)=>{
    const m=Math.round(((h%24)+24)%24*12)*5;
    return String(Math.floor(m/60)%24).padStart(2,"0")+":"+String(m%60).padStart(2,"0");
  };
  let lastHour=api.hour();
  const summons=new Summons(police,(name)=>{
    const when=clockAt(api.hour()+(summons.due?.hours??0)), list=summons.charges.join(", ");
    if(name==="summoned")escape.note(court,"You are summoned to appear at "+when+" for "+list+". Plead guilty or tell the judge your side. Anybody who does not come gets a warrant.");
    else if(name==="called")escape.note(court,"Your hearing starts now. The doors stay open until "+clockAt(api.hour()+DOORS)+".");
    else escape.note(court,"You did not appear. A warrant is out for your arrest, and every police car has it.");
    force.sound?.paper?.();
  });
  function courtCard(){
    const card=$("courtDate"),
      show=!criminal && !onDuty && !shop && !force.room && !police.unit && !fade && !police.afloat && (summons.due || summons.warrant);
    card.hidden=!show;
    if(!show)return;
    const text=summons.warrant?"Warrant out for you · Turn yourself in at the "+court
      :summons.open?"Hearing now, until "+clockAt(api.hour()+summons.due.hours+DOORS)+" · Take me to the "+court
      :"Court at "+clockAt(api.hour()+summons.due.hours)+" · "+summons.charges[0]+(summons.charges.length>1?" and "+(summons.charges.length-1)+" more":"");
    if(card.textContent!==text)card.textContent=text;
    card.classList.toggle("now",summons.open||summons.warrant);
  }
  $("courtDate").onclick=()=>travel(COURT);
  const force=cops(scene,police,{...api,
    ambulance:()=>rescue.van,
    siren:()=>shift?.unit,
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
  // ---- On duty ---------------------------------------------------------------------
  const shift=onDuty?policeWork(scene,town,{
    car:vehicle,
    walker:()=>shop||force.room?null:api.walker(),
    paused:api.paused,
    renderer:api.renderer,
    camera:api.camera,
    board:api.board,
    speak:api.speak,
    say:api.say,
    sound:()=>force.sound,
  },{
    ledger,
    walk:(...args)=>police.walk(...args),
    walkable:town.walkable,
    traffic:()=>trafficSim.nearbyCars(),
    shellOf:(c)=>trafficSim.shellOf(c),
  }):null;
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
  // ---- Escape, alleys, van, taxi, plane and gunfight --------------------------
  const alleyList = alleys(town.shops, town.buildings);
  const nearestAlley = (p) => alleyList.reduce((a, b) => (!a || distance(b, p) < distance(a, p) ? b : a), null);
  let alleyPin = null,
    taxiSpot = null,
    pickupRun = null,
    cabDrive = null,
    flightCut = null,
    hp = 100,
    fireCool = 0,
    aimTimer = 0,
    hurtFlash = 0,
    told = ""; // what the plate with the money says
  const COP_GUN = { range: 34, burst: 3, every: 0.24, pause: 1.9, spread: 0.14, team: "police", power: 14 };
  const MY_GUN = { range: 42, burst: 1, every: 0.22, pause: 0.28, spread: 0.02, team: "player", power: 36 };
  const cabColor = hired.find((m) => m.id === "taxi").colors[0][1];
  const smugglerVan = makeCar(scene);
  smugglerVan.set("van", 0x3a3f45);
  smugglerVan.car.visible = false;
  const waitingTaxi = makeCar(scene);
  waitingTaxi.set("taxi", cabColor);
  waitingTaxi.car.visible = false;
  const cabbieDraw = pedestrian(scene, "cabbie");
  const cabbie = { steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0, x: 0, z: 0, yaw: 0, pose: "waiting" };
  const contactDraw = pedestrian(scene, "criminal");
  const contactMan = { steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0, x: 0, z: 0, yaw: 0, pose: "seated", lift: 0.32 };
  const escape = new Escape(ledger, region, worlds, (name, data) => {
    if (name === "text") {
      if (data.from) {
        $("gps").classList.add("unread");
        if ($("phone").hidden || $("texts")?.hidden) {
          say(data.from + ": " + data.text);
          force.sound?.ding?.();
        }
      }
      os.text?.(data);
    } else if (name === "van") {
      say("The van is here · F to get in");
    } else if (name === "pickup") {
      const me = shop ? outside : api.walker() ?? vehicle;
      const yaw = me.yaw ?? 0;
      const fx = -Math.sin(yaw),
        fz = -Math.cos(yaw);
      const rx = Math.cos(yaw),
        rz = -Math.sin(yaw);
      // Pull up right alongside the player's car from 32 m ahead so it's right in view.
      const side = -laneSign;
      const endX = me.x + rx * (side * 3.4) + fx * 2.5;
      const endZ = me.z + rz * (side * 3.4) + fz * 2.5;
      pickupRun = {
        start: { x: endX + fx * 32, z: endZ + fz * 32 },
        end: { x: endX, z: endZ },
        yaw: yaw + Math.PI,
      };
      say("Pickup cab pulling up right next to you");
    } else if (name === "pickupReady") {
      if (!shop && !force.room && !police.custody && !fade && pickupRun) {
        if (!api.walker()) api.exitCar();
        const w = api.walker();
        if (w) w.yaw = bearing(w, pickupRun.end);
      }
      say("The cab is here · Sprint to it · C to jump in (50s)");
    } else if (name === "pickupMissed") {
      pickupRun = null;
      say("You missed the cab · It drove off");
    } else if (name === "guide") {
      const a = nearestAlley(shop ? outside : api.walker() ?? vehicle);
      if (a) {
        alleyPin = { x: a.front - a.side * 12, z: a.z, alley: a };
        say("Nearest alley marked on Maps · Tap Alley to walk there");
      }
    } else if (name === "identity") {
      force.sound?.paper?.();
      say("New identity · " + data);
    } else if (name === "gun") {
      force.sound?.cuffs?.();
      say("Pistol taken · Space or Click to shoot");
    } else if (name === "stage") {
      if (data !== "alley") alleyPin = null;
      os.text?.();
    }
  });
  function placeTaxi(at) {
    taxiSpot = at ? { x: at.x, z: at.z, yaw: at.yaw ?? 0 } : null;
  }
  function guideAlley() {
    const a = alleyPin?.alley ?? nearestAlley(shop ? outside : api.walker() ?? vehicle);
    if (!a) return say("No alley nearby");
    alleyPin = { x: a.front - a.side * 12, z: a.z, alley: a };
    leave();
    api.interrupt();
    if (!api.walker()) api.exitCar();
    const w = api.walker();
    const plan = footpath(w, "Alley", api.allowed, { x: alleyPin.x, z: alleyPin.z });
    if (plan) {
      api.route(plan);
      w.startSteps = w.steps;
      w.start({ run: true });
      say("Heading into the alley");
    } else say("Alley marked on Maps · Walk inside");
  }
  function enterHideout() {
    // One with plenty of road in front of it, for getting away.
    const ahead = (s) => (s.side * laneSign > 0 ? SOUTH - s.z : s.z - NORTH);
    const door = town.shops.filter((s) => s.style === FLATS).sort((a, b) => ahead(b) - ahead(a))[0] ?? town.shops[0];
    const w = api.walker();
    if (w && door) {
      w.x = door.x + door.side * 1.4;
      w.z = door.z;
      w.yaw = (-door.side * Math.PI) / 2;
    }
    enter({ ...door, style: HIDEOUT });
  }
  function finishFlight() {
    if (!flightCut) return;
    const to = escape.state.to;
    flightCut = null;
    document.body.classList.remove("film");
    escape.land("air");
    try {
      sessionStorage.setItem("racer-world", to);
      sessionStorage.setItem("racer-landing", "1");
    } catch {}
    location.reload();
  }
  function finishCabDrive() {
    if (!cabDrive || cabDrive.done) return;
    cabDrive.done = true;
    const at = cabDrive.at;
    dim("Undisclosed location", "The hangar", 1.5, () => {
      cabDrive = null;
      pickupRun = null;
      const w = api.walker();
      if (w) w.hidden = false;
      escape.board();
      enter({ style: HANGAR, x: at.x, z: at.z, side: 1 });
    });
  }
  function startCabDrive(at) {
    const start = pickupRun?.end ?? { x: at.x, z: at.z };
    const avenue = snapRoad(start.x);
    const farZ = start.z > -180 ? start.z - 180 : start.z + 180;
    const goal = { x: avenue + 120, z: snapRoad(farZ) };
    const nodes = streetNodes(start, goal);
    const plan = followRoad("Undisclosed hangar", nodes.length > 1 ? nodes : [start, { x: start.x, z: farZ }]);
    if (!api.walker()) api.exitCar();
    const w = api.walker();
    if (w) {
      w.stop();
      w.hidden = true;
    }
    cabDrive = {
      plan,
      s: 0,
      speed: 3,
      x: start.x,
      z: start.z,
      yaw: pickupRun?.yaw ?? 0,
      at,
      done: false,
    };
    say("In the cab · Driving to the undisclosed hangar · Space to skip");
  }
  function pickDestination(then) {
    if (escape.state.to && escape.state.to !== region) return then();
    const modal = $("departures");
    modal.replaceChildren();
    const title = document.createElement("h2");
    title.textContent = "Migrate  /  Where are we flying?";
    modal.append(title);
    for (const key of escape.places) {
      const dest = worlds[key];
      const btn = document.createElement("button");
      btn.textContent = dest.code + "     " + dest.city;
      btn.onclick = () => {
        modal.close();
        escape.state.to = key;
        ledger.save();
        then();
      };
      modal.append(btn);
    }
    const close = document.createElement("button");
    close.textContent = "Cancel";
    close.onclick = () => modal.close();
    modal.append(close);
    modal.showModal();
  }
  function boardCab() {
    if (api.paused() || fade || heist.busy || police.custody || shop || cabDrive) return false;
    const at = api.walker() ?? vehicle;
    if (escape.stage === "pickup" && escape.ready && pickupRun && distance(at, pickupRun.end) < 12) {
      boardPickup(at);
      return true;
    }
    if (escape.stage === "taxi" && taxiSpot && distance(at, taxiSpot) < 12) {
      escape.ride();
      dim("Taxi", "Heading to your brother’s place", 2.4, () => {
        escape.arrived();
        taxiSpot = null;
        if (!api.walker()) api.exitCar();
        enterHideout();
      });
      return true;
    }
    return false;
  }
  function boardPickup(at) {
    if (cabDrive) return;
    startCabDrive(at);
  }
  function spawnPickup() {
    if (escape.busy || shop || force.room || police.custody) return false;
    return escape.callPickup();
  }
  function openSeaPicker() {
    const modal = $("departures");
    modal.replaceChildren();
    const title = document.createElement("h2");
    title.textContent = "Open sea  /  Cross the water";
    modal.append(title);
    for (const key of escape.places) {
      const dest = worlds[key];
      const btn = document.createElement("button");
      btn.textContent = dest.code + "     " + dest.city + "   ·   By sea";
      btn.onclick = () => {
        modal.close();
        if (!escape.sail(key)) return;
        dim("Open sea", "Crossing to " + dest.city, 2.8, () => {
          escape.land("sea");
          try {
            sessionStorage.setItem("racer-world", key);
            sessionStorage.setItem("racer-landing", "1");
          } catch {}
          location.reload();
        });
      };
      modal.append(btn);
    }
    const close = document.createElement("button");
    close.textContent = "Stay here";
    close.onclick = () => modal.close();
    modal.append(close);
    modal.showModal();
  }
  function shoot() {
    const w = api.walker();
    if (!state.gun || !w || shop || force.room || police.custody || fade || escape.arriving || fireCool > 0) return false;
    fireCool = MY_GUN.pause;
    police.provoke();
    aimTimer = 0.85;
    const standing = police.officers.filter((o) => !o.down);
    const fx = -Math.sin(w.yaw),
      fz = -Math.cos(w.yaw);
    let best = null,
      bestScore = Infinity;
    for (const o of standing) {
      const dx = o.x - w.x,
        dz = o.z - w.z,
        d = Math.hypot(dx, dz);
      if (d > MY_GUN.range || d < 0.5) continue;
      const dot = (dx * fx + dz * fz) / d;
      if (dot < 0.35 && d > 16) continue;
      const score = d * (1.4 - Math.max(0, dot));
      if (score < bestScore) {
        best = o;
        bestScore = score;
      }
    }
    const tx = best ? best.x : w.x + fx * 35,
      tz = best ? best.z : w.z + fz * 35,
      ty = best ? 1.3 : 1.35;
    const yaw = Math.atan2(w.x - tx, w.z - tz);
    w.aim = { x: tx, z: tz };
    const from = { x: w.x - Math.sin(yaw) * 0.45, y: 1.42, z: w.z - Math.cos(yaw) * 0.45 };
    const gap = Math.hypot(tx - from.x, tz - from.z);
    guns.fire(from, { x: tx, y: ty, z: tz }, MY_GUN, { shot: 0, vx: 0, vz: 0 }, gap);
    if (police.fighting > 0 && police.fighting < 1.2) force.cue("shots");
    return true;
  }
  // Rooms are built the first time somebody walks in.
  const rooms = {};
  const roomFor = (style) => {
    const [kind, build] = {
      [HOME]: ["home", () => apartment(tv.texture, { garden: region === "uk", machines: pcs })],
      [APPLE]: ["apple", () => techStore("apple", pcs)],
      [MICROSOFT]: ["microsoft", () => techStore("microsoft", pcs)],
      [JEWELER]: ["jeweler", jeweler],
      [DEALER]: ["showroom", () => showroom(cars)],
      [COURT]: ["court", courtroom],
      [BAR]: ["pub", pub],
      [FLATS]: ["flat", flat],
      [NEWS]: ["studio", () => tv.room],
      [HANGAR]: ["hangar", hangar],
      [HIDEOUT]: ["hideout", () => hideout(escape)],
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
  // ---- Computers and houses ---------------------------------------------------
  function lookAtComputer(product) {
    const desk = $("carDesk"),
      close = Object.assign(document.createElement("button"), { className: "carClose", textContent: "×" });
    close.setAttribute("aria-label", "Close");
    close.onclick = closeCar;
    api.walker()?.stop();
    desk.replaceChildren(
      close,
      pcCard(product, {
        owned: pcs.owns(product.id),
        cash: state.cash,
        buy(id) {
          if (!pcs.buy(id)) return;
          force.sound?.register?.();
          rooms.home?.showDevice?.();
          closeCar();
          say(product.name + " · It is on the desk at home");
        },
      }),
    );
    desk.hidden = false;
  }
  let computing = null;
  function useComputer(pc) {
    api.walker()?.stop();
    api.interrupt?.();
    computing = openComputer({
      device: pc,
      homes: houses,
      ledger,
      news,
      clock: () => api.time(),
      drive: () => goToHouse(),
      onClose: () => {
        computing = null;
        say("Computer off");
      },
    });
    say(pc.name);
  }
  // After buying a house: out of wherever you are and on the way there.
  function goToHouse() {
    if (shop) leave();
    travel(HOME);
  }
  function buyHouse(id) {
    if (onDuty) return say("Not while you are on duty"), false;
    if (!houses.buy(id)) return say("Not enough money for that one"), false;
    const h = houseById(id);
    say("Bought · " + h.address);
    return true;
  }
  // Where a car waits outside a door, on the correct side of the street.
  const kerb = ({ side, avenue, z }) => ({ x: avenue - side * 7.4, z, yaw: side * laneSign > 0 ? Math.PI : 0 });
  // The car waits at the kerb outside, with the engine running.
  function collect(line) {
    const { side, avenue, z } = shop;
    closeCar();
    dim(cars.current.name, line, 1.7, () => {
      leave();
      api.changeCar(kerb({ side, avenue, z }));
      api.seatCar();
      say(cars.current.name + " · " + cars.current.top + " mph");
    });
  }
  // From the phone: one of your own cars is brought round.
  function swap(id) {
    if (id === state.drives) return true;
    if (onDuty) return say("The station only hands out this one"), false;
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
      return say("Bail is " + currency + police.bail + " · You have " + money(state.cash));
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
    const name = doorName(target);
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
    if (onDuty) return say("Not while you are on duty");
    if (api.paused()) return say("Resume to travel");
    if (police.afloat) return say("Take a slipway ashore first");
    if (shop?.style === style) return say(style === HOME ? "You are home" : style > HOME ? "You are inside" : "Walk up to the counter");
    leave();
    api.interrupt();
    const w = api.walker();
    const target = (style === HOME && homeDoor()) || nearestShop(town.shops.filter((s) => !s.house), close ?? w ?? vehicle, style);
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
    if (onDuty) return say("You already have a job · You are on duty");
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
    if (onDuty) return say("Not while you are on duty");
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
    if (target.house && !houses.owns(target.house)) {
      const h = houseById(target.house);
      return say(h.forSale ? h.address + " · For sale · " + currency + h.price.toLocaleString("en") + " · Buy it in Homes on your phone" : h.address + " · Somebody lives here");
    }
    if (target.house) {
      const h = houseById(target.house);
      target.label = h.address;
      if (state.home !== h.id) houses.live(h.id);
      return dim(h.address, h.hood + " · " + h.bedrooms + " bedrooms", 1.2, () => {
        step();
        force.sound?.ding();
        say("Home · " + h.address);
      });
    }
    if (target.style !== HOME) {
      step();
      return say(venue(shop.style).name + (shop.style === JEWELER ? " · X beside a case" : shop.style > HOME ? room.welcome ?? "" :(criminal ? " · F robs the till" + (shop.style === BAR ? " or a wallet" : "") : " · Approach the counter")));
    }
    // Twelve floors up, in the cities that still have Bayview Apartments.
    dim(venue(HOME).name, "12th floor", 1.5, () => {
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
    const w = api.walker();
    if (w && !shop && !force.room && police.fighting > 0)
      list.push({ x: w.x, z: w.z, r: 0.65, team: "player", hit({ power }) {
        hp = Math.max(0, hp - power);
        hurtFlash = 0.35;
        if (hp <= 0) {
          hp = 100;
          police.bust();
        }
      } });
    for (const o of police.officers)
      if (!o.down)
        list.push({ x: o.x, z: o.z, r: 0.65, team: "police", hit({ power }) {
          police.wound(o, power);
        } });
    return list;
  }
  // The car that is waiting outside, as long as they have not caught up.
  const getaway = (w) => !!w && police.ambushed && !shop && !police.scene && distance(w, vehicle) < 16;
  const nearOpenSea = (sea) => sea.boat && !escape.busy && !police.custody && !fade && (vehicle.z < NORTH + 45 || vehicle.z > SOUTH - 45 || vehicle.x < WEST + 30);
  const hub=terminal(scene,ledger,()=>!!(police.unit || heist.hot || police.custody),say);

  // ---- On the street: talking, punching and taking cars ----------------------
  let street = null, // who or what F would act on right now
    swing = 0, // seconds into a punch, or 0
    landed = false,
    theft = null, // a car being broken into
    scaredUntil = 0, // after a punch, people nearby keep their distance
    clock = 0;
  const stopped = new Map(); // how often each person has been talked to
  const streetFree = (w) => !!w && !shop && !force.room && !police.custody && !police.scene && !heist.busy && !fade && !theft && !escape.busy;
  // People who come over to talk, and the conversations you start with F.
  const passersby = strangers({
    crowd: api.crowd,
    speak: api.speak,
    // Nobody stops for a chat while the police are on to you.
    free: (w) => streetFree(w) && !police.unit && !onDuty && !criminal && !api.paused() && $("phone").hidden && !(w.air > 0),
    facts() {
      const open = town.shops.filter((s) => s.style < HOME && s.style !== FLATS);
      const place = open.length ? venue(open[Math.floor(clock / 97) % open.length].style).name : "";
      return {
        city: world.city,
        time: clockAt(api.hour()),
        weather: String(api.weather() || "clear").toLowerCase(),
        wanted: !!(police.unit || heist.hot),
        place,
        car: cars.current?.name ?? "",
      };
    },
  });
  function talkTo(p) {
    const w = api.walker(),
      times = stopped.get(p.id) ?? 0;
    stopped.set(p.id, times + 1);
    const line = chat({
      id: p.id,
      times,
      city: world.city,
      weather: api.weather(),
      hour: api.hour(),
      mode: onDuty ? "police" : criminal ? "criminal" : anthropic ? "anthropic" : "",
      wanted: !!(police.unit || heist.hot),
      scared: clock < scaredUntil,
    });
    const meet = api.crowd.talk(p, w, 2.2 + line.length * 0.07);
    if (!meet) return;
    w.stop();
    w.yaw = Math.atan2(w.x - p.x, w.z - p.z);
    // An ordinary passer-by is up for a proper chat. Somebody scared, tired of
    // you or facing a mask just says their piece.
    if (times < 3 && clock >= scaredUntil && !criminal && !onDuty && !(police.unit || heist.hot)) return passersby.start(p, meet, line);
    meet.talking = true;
    say("“" + line + "”");
    api.speak(line, p.woman ? "stoppedWoman" : "stoppedMan", { variant: p.id }).then(() => (meet.talking = false));
  }
  // Q on foot: a right hand at whoever is in front.
  function punch() {
    const w = api.walker();
    if (api.paused() || !streetFree(w) || swing || w.air > 0 || onDuty) return false;
    swing = 1e-4;
    landed = false;
    w.stop();
    w.pose = "punch";
    w.swing = 0;
    force.sound?.punch?.(false);
    return true;
  }
  function blow(w) {
    const at = fist(w),
      p = api.crowd.nearest(at.x, at.z, 0.85);
    if (!p) return;
    api.crowd.knock(p, w);
    force.sound?.punch?.(true);
    scaredUntil = clock + 20;
    api.shake?.(0.25);
    if (criminal || police.wanted) return say("Knocked them down");
    const fine = police.charge(80, "Assault", "Punched somebody in " + world.city);
    say("Knocked them down · Assault reported" + fine);
  }
  // Glass first, then the door, then the car is yours to drive.
  function breakIn(c) {
    const w = api.walker();
    theft = { c, t: 0 };
    c.speed = 0;
    c.stalled = Math.max(c.stalled ?? 0, 3);
    w.stop();
    w.yaw = Math.atan2(w.x - c.x, w.z - c.z);
    w.pose = "smash";
    w.swing = 0;
    say("Breaking in…");
  }
  function drawStreet(dt, w) {
    clock += dt;
    if (swing) {
      swing += dt;
      if (w) w.swing = swing / 0.42;
      if (!landed && swing > 0.16 && w) {
        landed = true;
        blow(w);
      }
      if (swing > 0.42 || !w) {
        swing = 0;
        if (w?.pose === "punch") w.pose = "";
      }
    }
    if (theft) {
      const { c } = theft;
      theft.t += dt;
      if (w) w.swing = theft.t / 0.55;
      if (theft.t > 0.3 && !theft.glass) {
        theft.glass = true;
        force.sound?.glass?.();
      }
      c.ajar = Math.max(0, Math.min(1, (theft.t - 0.55) / 0.45));
      if (theft.t > 1.15 || !w) {
        theft = null;
        if (!w) return;
        w.pose = "";
        c.taken = true;
        c.ajar = 0;
        c.stalled = 0;
        cars.steal(trafficSim.kindOf(c), trafficSim.colorOf(c));
        api.changeCar({ x: c.x, z: c.z, yaw: c.yaw }, true);
        api.seatCar();
        force.sound?.door?.();
        if (criminal || police.wanted) say(cars.current.name + " · Drive");
        else {
          const event = police.violation({ title: "Car theft", detail: "Stole a car in " + world.city, fine: 250 });
          say(event || cars.current.name + " · The owner is calling the police");
        }
      }
    }
  }
  function interact() {
    if (api.paused() || fade || heist.busy) return;
    const w = api.walker();
    if (police.custody === "jail") {
      const { room: cell } = force;
      if (cell.spot(w)) sleep(cell.bed, "Lights out", () => police.sleepIn());
      return;
    }
    if (police.custody) return;
    if (passersby.open) return;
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
      } else if (spot === "product") {
        if ($("carDesk").hidden) lookAtComputer(room.spot(w).product);
        else closeCar();
      } else if (spot === "computer") {
        const pc = pcs.current;
        if (!pc) return say("Your desk · The Apple Store and the Microsoft Store are on Eden Walk");
        useComputer(pc);
      } else if (spot === "surrender") {
        if (!police.docket.count) return say("You have no open charges");
        if (heist.hot || police.unit || marine.phase) return say("Not with the police after you");
        leave();
        api.interrupt();
        police.surrender(summons.due ? "hearing" : "surrender", api.hour());
      } else if (spot === "smuggler") {
        const line = "Plane's fuelled and ready for " + escape.city + ". Step up to the plane or press F again to get in the passenger seat.";
        room.talked = true;
        room.man.talking = true;
        say("Smuggler: “" + line + "”");
        api.speak(line, "smuggler").then(() => (room.man.talking = false));
      } else if (spot === "fly") {
        pickDestination(() => {
          escape.fly();
          flightCut = { scene: passage(), t: 0, spoke: false };
          flightCut.scene.paint(cabColor);
          document.body.classList.add("film");
        });
      } else if (spot === "brother") {
        const line = "You made it! Whole world's watching you on TV. I got you a new passport and a piece on the table. Grab both. I think they traced the cab, so I left a car running outside. Jump in and lose them.";
        room.man.talking = true;
        say("Big bro: “" + line + "”");
        api.speak(line, "brother").then(() => (room.man.talking = false));
        escape.briefed();
      } else if (spot === "passport") escape.passport();
      else if (spot === "pistol") escape.pistol();
      else if (spot === "door" && shop.style === HIDEOUT) {
        if (!escape.renamed || !escape.armed) return say("Take the passport and the gun first");
        const door = shop;
        escape.go();
        leave();
        // A car is waiting at the kerb, facing the same way the police come from
        // behind.
        api.changeCar(kerb(door), true);
        police.ambush(api.walker(), door);
        say("The car is running · F to jump in");
      } else if (shop.style < HOME || spot === "door") leave();
    } else if (shift?.act(w)) return;
    else if (api.games?.()?.use(w)) return;
    else if (getaway(w)) api.board();
    else if (boardCab()) return;
    else if (escape.ready && escape.alley && w && distance(w, vanAt(escape.alley, escape.van)) < 6) {
      dim("Undisclosed location", "Keep your head down", 2.2, () => {
        escape.board();
        enter({ style: HANGAR, x: w.x, z: w.z, side: 1 });
      });
    } else if (nearOpenSea(api.sea())) {
      openSeaPicker();
    } else if (hub.interact(w)) return;
    else if (street?.person && streetFree(w)) talkTo(street.person);
    else if (street?.car && streetFree(w)) breakIn(street.car);
    else if (near?.style === FLATS) criminal ? crime() : say(venue(FLATS).name + " · Residents only");
    else if (near && w) enter(near);
    else if (!w) api.exitCar();
    else say("Move closer to a door");
  }
  // The key to press, and what it does.
  function prompt(button, key, text) {
    if (button.dataset.said === key + text) return;
    button.dataset.said = key + text;
    button.replaceChildren(Object.assign(document.createElement("kbd"), { textContent: key }), text);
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
    get chase() { return chaseRun; },
    state,ledger,police,force,hub,shift,rules,summons,garage:cars,houses,pcs,buyHouse,goToHouse,useComputer,
    get computing() { return !!computing; },marine,guns,news,tv,os,report,escape,shoot,placeTaxi,enterHideout,guideAlley,spawnPickup,boardCab,
    get alleyPin() { return alleyPin; },
    get ridingCab() { return cabDrive ? { x: cabDrive.x, z: cabDrive.z, yaw: cabDrive.yaw, speed: cabDrive.speed } : null; },
    skipCabDrive: finishCabDrive,
    get flying() { return !!flightCut; },
    get hp() { return hp; },
    get hurtFlash() { return hurtFlash; },
    flightFrame(dt, renderer) {
      if (!flightCut) return false;
      flightCut.t += dt;
      const [shot] = flightCut.scene.shot(flightCut.t);
      if (shot === 2 && !flightCut.spoke) {
        flightCut.spoke = true;
        flightCut.scene.talking = true;
        api.speak("Stay low when we touch down. Your brother has a taxi waiting for you.", "smuggler").then(() => {
          if (flightCut) flightCut.scene.talking = false;
        });
      }
      if (flightCut.scene.frame(renderer, flightCut.t)) finishFlight();
      return true;
    },
    skipFlight: finishFlight,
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
      marine.call(60);
    },
    // Tyres on the road again after the water.
    ashore(car) {
      police.afloat = false;
      if (escape.stage === "landing") {
        escape.ashore();
        placeTaxi({ x: car.x + (car.x < -100 ? -8 : 8), z: car.z + 6, yaw: 0 });
        say("Ashore · A taxi is waiting nearby");
      }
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
    punch,
    crime,
    leave,
    heist,
    // The player picked up the controls again.
    takeover() {
      fleeing = false;
    },
    doors: town.shops,
    strangers: passersby,
    get hot() {
      return heist.hot;
    },
    // Everything said out loud that is not a driving command.
    hear(text) {
      if (force.hear(text)) return true;
      // Whoever is talking to you hears it, apart from short orders like "get in".
      if (passersby.open && !(speechOrder(text) && text.trim().split(/\s+/).length < 4) && passersby.hear(text)) return true;
      const t = text.toLowerCase();
      if (shift && !shop && shift.hear(t)) return true;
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
      escape.abort();
      rules.reset();
      shift?.reset();
      police.afloat = false;
      story = {};
      rescue.reset();
      trafficSim.recover();
      fleeing = false;
      fade = null;
      payoff = 0;
      hp = 100;
      fireCool = aimTimer = hurtFlash = 0;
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
    // What passers-by stop and look at.
    get spectacle() {
      return police.wreck ?? rescue.victims.find((v) => v.stage !== "aboard")?.car ?? null;
    },
    paintOf: trafficSim.paintOf,
    contact: trafficSim.contact,
    // What the police car has to steer around, and who is getting out of its way.
    get solid() {
      return trafficSim.solid.filter((c) => !(c.suspect && ["cruise", "flee", "yield"].includes(c.state)));
    },
    get soft() {
      return trafficSim.soft;
    },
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
    update(dt, time, mph, day, thundering) {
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
      if (thundering && !storming) report("thunder", { at: vehicle });
      storming = thundering;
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
      fireCool = Math.max(0, fireCool - dt);
      aimTimer = Math.max(0, aimTimer - dt);
      hurtFlash = Math.max(0, hurtFlash - dt);
      if (w && !shop && !force.room && police.fighting > 0) {
        for (const o of police.shooters)
          guns.aim(o, { x: o.x, y: 1.45, z: o.z }, { x: w.x, y: 1.3, z: w.z, vx: 0, vz: 0 }, COP_GUN, dt);
      } else hp = Math.min(100, hp + 10 * dt);
      guns.update(dt, targets(sea), (x, z) => !sea.mode && !town.walkable(x, z) && !onRoad(x, z));
      tracers.update(dt, guns.bullets, !shop && !force.room);
      const shut=!!api.games?.()?.closed;
      trafficSim.close(shut);
      police.lenient=escape.arriving || onDuty || shut;
      if(!cityChase)police.truce=shut;
      let event=police.update(dt,vehicle,mph,shop?outside:w,shop?(heist.shop===shop&&heist.hot?"robbery":true):false);
      if(chaseRun){
        // The clock only runs out on the street.
        const line=chaseRun.update(dt,!shop&&!force.room&&!sea.mode&&!flightCut&&!police.custody);
        if(line){police.announce(line);event=line;}
        const hud=document.getElementById("chaseHud"),text=chaseRun.banner;
        if(hud.textContent!==text)hud.textContent=text;
        hud.hidden=!!police.custody;
        hud.classList.toggle("hot",chaseRun.stage==="chase"&&chaseRun.heat>=4);
        hud.classList.toggle("over",chaseRun.stage==="over");
      }
      // Red lights, stop signs and the right side of the road.
      const driving = !onDuty && !shut && !api.walker() && !shop && !force.room && !sea.mode && !police.custody;
      const broken = driving ? rules.update(dt, vehicle, mph, time) : (rules.reset(), []);
      for (const offence of broken) event = police.violation(offence) || event;
      const hour = api.hour();
      if (!onDuty) summons.update((hour - lastHour + 24) % 24);
      lastHour = hour;
      courtCard();
      if(payoff){
        ledger.earn("Robbery",payoff);
        event="Got away · +" + currency +payoff;
        police.announce(event);
        payoff=0;
      }
      w=api.walker();
      if (w) {
        w.armed = !!state.gun && !shop && !force.room;
        if (aimTimer <= 0) w.aim = null;
      }
      const outdoors = !shop && !force.room;
      drawStreet(dt, outdoors ? w : null);
      passersby.tick(dt, outdoors ? w : null);
      if (!onDuty && !cityChase) escape.update(dt, {
        walker: outdoors ? w : null,
        hunted: !!(police.unit || heist.hot || marine.phase),
        alley: outdoors && w ? nearestAlley(w) : null,
      });
      if (escape.stage === "coming" && escape.alley && outdoors) {
        const vp = vanAt(escape.alley, escape.van);
        smugglerVan.car.visible = true;
        smugglerVan.car.position.set(vp.x, 0, vp.z);
        smugglerVan.car.rotation.y = vp.yaw;
        smugglerVan.roll(vp.speed * dt * (vp.reversing ? -1 : 1), 0);
      } else smugglerVan.car.visible = false;
      if (cabDrive && outdoors) {
        cabDrive.speed = Math.min(18, cabDrive.speed + 7 * dt);
        cabDrive.s = Math.min(cabDrive.plan.length, cabDrive.s + cabDrive.speed * dt);
        const pts = cabDrive.plan.path;
        let i = 1;
        while (i < pts.length - 1 && pts[i].s < cabDrive.s) i++;
        const a = pts[i - 1],
          b = pts[i] ?? a,
          span = Math.max(0.001, b.s - a.s),
          k = Math.min(1, Math.max(0, (cabDrive.s - a.s) / span));
        const nx = a.x + (b.x - a.x) * k,
          nz = a.z + (b.z - a.z) * k;
        if (Math.hypot(nx - cabDrive.x, nz - cabDrive.z) > 0.01) {
          const want = Math.atan2(cabDrive.x - nx, cabDrive.z - nz);
          cabDrive.yaw += angle(want - cabDrive.yaw) * Math.min(1, dt * 8);
        }
        cabDrive.x = nx;
        cabDrive.z = nz;
        if (w) {
          w.x = nx;
          w.z = nz;
          w.yaw = cabDrive.yaw;
        }
        waitingTaxi.car.visible = true;
        waitingTaxi.car.position.set(nx, 0, nz);
        waitingTaxi.car.rotation.y = cabDrive.yaw;
        waitingTaxi.roll(cabDrive.speed * dt, 0);
        if (waitingTaxi.rig?.hazards) waitingTaxi.rig.hazards.visible = false;
        const sin = Math.sin(cabDrive.yaw),
          cos = Math.cos(cabDrive.yaw);
        contactMan.x = nx + cos * 0.42 - sin * 0.1;
        contactMan.z = nz - sin * 0.42 - cos * 0.1;
        contactMan.yaw = cabDrive.yaw;
        contactDraw(contactMan, true, time);
        cabbieDraw(cabbie, false, time);
        if (cabDrive.s >= Math.min(cabDrive.plan.length, 195)) finishCabDrive();
      } else if (escape.stage === "pickup" && pickupRun && outdoors) {
        const u = Math.min(1, Math.max(0, escape.van / PICKUP_ARRIVAL));
        const e = 1 - (1 - u) ** 2.4;
        const px = pickupRun.start.x + (pickupRun.end.x - pickupRun.start.x) * e;
        const pz = pickupRun.start.z + (pickupRun.end.z - pickupRun.start.z) * e;
        const spd = u < 1 ? (32 * 2.4 * (1 - u) ** 1.4) / PICKUP_ARRIVAL : 0;
        waitingTaxi.car.visible = true;
        waitingTaxi.car.position.set(px, 0, pz);
        waitingTaxi.car.rotation.y = pickupRun.yaw;
        waitingTaxi.roll(spd * dt, 0);
        if (waitingTaxi.rig?.hazards) waitingTaxi.rig.hazards.visible = Math.sin(time * 9) > 0;
        // The other criminal riding in the passenger seat.
        const sin = Math.sin(pickupRun.yaw),
          cos = Math.cos(pickupRun.yaw);
        contactMan.x = px + cos * 0.42 - sin * 0.1;
        contactMan.z = pz - sin * 0.42 - cos * 0.1;
        contactMan.yaw = pickupRun.yaw;
        contactDraw(contactMan, true, time);
        cabbieDraw(cabbie, false, time);
      } else if (escape.stage === "taxi" && outdoors) {
        if (!taxiSpot) {
          const me = w ?? vehicle;
          taxiSpot = { x: me.x + 5, z: me.z - 2, yaw: 0 };
        }
        waitingTaxi.car.visible = true;
        waitingTaxi.car.position.set(taxiSpot.x, 0, taxiSpot.z);
        waitingTaxi.car.rotation.y = taxiSpot.yaw;
        if (waitingTaxi.rig?.hazards) waitingTaxi.rig.hazards.visible = Math.sin(time * 7) > 0;
        const me = w ?? vehicle;
        cabbie.x = taxiSpot.x + Math.cos(taxiSpot.yaw) * 1.75;
        cabbie.z = taxiSpot.z - Math.sin(taxiSpot.yaw) * 1.75;
        cabbie.yaw = Math.atan2(cabbie.x - me.x, cabbie.z - me.z);
        cabbieDraw(cabbie, true, time);
        contactDraw(contactMan, false, time);
      } else {
        waitingTaxi.car.visible = false;
        cabbieDraw(cabbie, false, time);
        contactDraw(contactMan, false, time);
      }
      rescue.update(dt);
      force.update(dt,time,!shop && !force.room);
      drawRescue(dt,time,!shop && !force.room,day);
      // Whoever was hit waits there until the police are done.
      for(const c of trafficSim.nearbyCars())if(c.stalled>0 && police.unit && (police.wreck||police.scene))c.stalled=Math.max(c.stalled,5);
      shift?.update(dt,time,mph,shop||force.room?null:w,!shop && !force.room && !sea.mode,day);
      patrol=trafficSim.update(dt,time,vehicle,shop?null:w,day,shift?[...police.streetCars,...shift.cars]:police.streetCars,api.onTrafficImpact,rescue,
        shift?.lead && !sea.mode?{x:vehicle.x,z:vehicle.z,yaw:vehicle.yaw,speed:mph/2.237,curve:api.curve(),reach:42+mph*.8}:null,shift?.beat.runner?[shift.beat.runner]:[]);
      if(event){say(event);lastEvent=event}
      const alert=$("patrolAlert"),jailed=police.custody==="jail";
      const left=jailed?police.scene.nights-police.served:0;
      const gunHud = police.fighting > 0 && w && outdoors ? "Gunfight · HP " + Math.ceil(hp) + "% · Space / Click to shoot" : "";
      const cabHud = cabDrive ? "In the cab · Heading to the hangar · Space to skip" : "";
      const message=jailed?left+(left===1?" night left":" nights left"):cabHud||gunHud||escape.instruction||marine.instruction||police.instruction||(shift && !shop?shift.say():"")||heist.instruction+(heist.response<Infinity && !(shop && (shop.style===JEWELER || shop.style===BAR || shop.style===FLATS) && !fleeing)?(w?" · Get to your car":" · Drive"):"");
      alert.classList.toggle("countdown",heist.response<Infinity && !police.instruction && !gunHud && !escape.instruction);
      if(heist.response<Infinity)alert.style.setProperty("--remaining", (100*heist.response/heist.delay)+"%");
      if(alert.textContent!==message)alert.textContent=message;
      alert.hidden=!message;
      if(message && $("notice").textContent===message)$("notice").classList.remove("on"); // once is enough
      // Clear an old police notice once its message has run out.
      if(lastEvent && !message){
        const route=api.heading();
        if($("notice").textContent===lastEvent)say(route?"Driving to "+route:w?"On foot":"Free drive");
        lastEvent="";
      }
      document.body.classList.toggle("pursuit",(!!police.unit || marine.phase==="chase" || !!shift?.beat.siren) && !force.room);
      document.body.classList.toggle("hurt", hurtFlash > 0);
      near = null;
      let hint = "",
        hintKey = "F",
        offer = "";
      if (jailed) {
        hint = force.room.spot(w)?.hint ?? "";
        offer = "Post bail · " + currency + police.bail;
      } else if (shop) {
        const spot = room.spot(w);
        const b = businesses[shop.style];
        if (spot?.id !== "car" && spot?.id !== "product") closeCar();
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
      } else if (shift?.hint(w)) {
        hint = shift.hint(w);
      } else if (api.games?.()?.hint(w)) {
        hint = api.games?.().hint(w);
      } else if (getaway(w)) {
        hint = "Get in the car";
      } else if (escape.stage === "pickup" && escape.ready && pickupRun && distance(w ?? vehicle, pickupRun.end) < 12) {
        hint = escape.instruction;
        hintKey = "C";
      } else if (escape.ready && escape.alley && w && distance(w, vanAt(escape.alley, escape.van)) < 6) {
        hint = "Get in the van";
      } else if (escape.stage === "taxi" && taxiSpot && distance(w ?? vehicle, taxiSpot) < 12) {
        hint = "Get in the taxi";
        hintKey = "C";
      } else if (nearOpenSea(sea)) {
        hint = "Cross the open sea";
      } else if (w && !police.scene) {
        const n = nearestShop(town.shops, w);
        if (n && distance(n, w) < 5 && !onDuty) {
          near = n;
          if (n.house) {
            const h = houseById(n.house);
            hint = houses.owns(h.id) ? "Go home · " + h.address : h.forSale ? h.address + " · For sale · " + currency + h.price.toLocaleString("en") : h.address;
            if (!houses.owns(h.id)) near = null;
          } else hint = n.style === FLATS ? (criminal ? "Break into " + venue(n.style).name : "") : "Enter " + venue(n.style).name;
        }
      }
      hub.update(w??vehicle,dt,heist.clock);
      if(!shop && !police.scene && !hint && hub.spot(w)) hint=hub.spot(w);
      // Somebody to talk to, or a car to take, when nothing else is here.
      street = null;
      if (!hint && streetFree(w) && outdoors && !(w.air > 0) && !fleeing && !cabDrive && !passersby.open) {
        const person = api.crowd.nearest(w.x, w.z, 2.1),
          car = onDuty ? null : stealable(trafficSim.nearbyCars(), w);
        if (person && (!car || person.d < car.d)) {
          street = { person };
          hint = "Talk";
        } else if (car) {
          street = { car: car.car };
          hint = "Break into the car";
        }
      }

      if (heist.busy || fade || fleeing || cabDrive) hint = offer = "";
      const illegal = $("crime");
      illegal.hidden = !offer || !$("orderDesk").hidden || !$("phone").hidden;
      if (offer) prompt(illegal, "X", offer);
      illegal.classList.toggle("bail", jailed);
      const button = $("interact");
      button.hidden = !hint || !$("orderDesk").hidden || !$("phone").hidden;
      if (hint) prompt(button, hintKey, hint);
      if (!button.hidden && hint === alert.textContent) alert.hidden = true; // the button says it already
      $("leaveRoom").hidden = !shop || shop.style === HANGAR || shop.style === HIDEOUT || !$("carDesk").hidden || heist.busy || !!fade || !$("phone").hidden;
      const status =
        money(state.cash) +
        (state.alias ? " · " + state.alias : "") +
        (state.gun ? " · Armed" : "") +
        (heist.loot ? " · Bag " + currency + heist.loot : "") +
        (state.job === null ? "" : " · " + businesses[state.job].role) +
        (shift ? " · " + state.duty.arrests + (state.duty.arrests === 1 ? " arrest" : " arrests") + " · " + state.duty.tickets + (state.duty.tickets === 1 ? " ticket" : " tickets") : "") +
        (!w && patrol && !police.custody && !onDuty && !cityChase ? " · Patrol nearby" : "");
      if (told !== status) {
        // The money on a plate, everything else next to it.
        told = status;
        $("cityStatus").replaceChildren(...status.split(" · ").map((text, i) => Object.assign(document.createElement(i ? "span" : "b"), { textContent: text })));
      }
    },
  };
}
