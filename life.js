import {Patrol} from "./patrol.js";
import {cops} from "./cops.js";
import { businesses, economy, nearestShop } from "./career.js";
import { distance, followRoad, places, streetNodes, snap } from "./navigation.js";
import { footpath } from "./footpath.js";
import { interior } from "./interior.js";
import { traffic } from "./traffic.js";
import { Walker } from "./explore.js";

export function shopRoute(vehicle, target) {
  const style = target.style;
  const curb = { x: target.avenue + target.side * -6.95, z: target.z };
  const turn = { x: target.avenue, z: snap(target.z) };
  const same = Math.abs(vehicle.x - target.avenue) < 8;
  const nodes = same ? [vehicle] : streetNodes(vehicle, turn);
  const from = nodes.at(-1);
  if (Math.abs(from.z - curb.z) > 24)
    nodes.push({
      x: target.avenue + Math.sign(from.z - curb.z) * 2.2,
      z: curb.z + Math.sign(from.z - curb.z) * 19,
    });
  const plan = followRoad(businesses[style].name, [...nodes, curb]);
  plan.destinationShop = target;
  return plan;
}

export function cityLife(scene, town, vehicle, api) {
  const $ = (id) => document.getElementById(id);
  const trafficSim = traffic(scene);
  let storage;
  try {
    storage = localStorage;
  } catch {}
  const ledger = economy(storage),
    state = ledger.state;
  // Dispatch runs on the local model and picks from the tactics on offer.
  async function choose(chase){
    const res=await fetch("/api/dispatch",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(chase),signal:AbortSignal.timeout(4000)});
    return (await res.json()).tactic;
  }
  const police=new Patrol(ledger,Math.random,{storage,choose,walkable:town.walkable,emit:(name,data)=>force.cue(name,data)});
  const force=cops(scene,police,{...api,
    facts:()=>({
      trip:api.trip(),
      hour:api.hour(),
      job:state.job===null?"":businesses[state.job].role,
      places:[...Object.keys(places),...businesses.map(b=>b.name)],
      roles:businesses.map(b=>b.role),
    }),
  });
  let lastEvent="";
  const { say } = api;
  let room,
    shop,
    outside,
    near,

    progress = 0,
    wanted = -1,
    patrol = false;
  function leave() {
    if (!shop) return;
    const w = outside;
    shop = null;
    $("orderDesk").hidden = true;
    progress = 0;
    wanted = -1;
    api.setWalker(w);
    say("Back on the street");
  }
  function walkTo(target) {
    const w = api.walker();
    const dest = { x: target.x + target.side * 1.3, z: target.z };
    const name = businesses[target.style].name;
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
    if (shop?.style === style) return say("Walk up to the counter");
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
          say("Shift complete · +$" + b.pay);
        } else {
          wanted = (wanted + 1 + Math.floor(Math.random() * 2)) % 3;
          say("Order filled");
          work();
        }
      };
      $("choices").append(btn);
    });
  }
  function interact() {
    if (api.paused() || police.custody) return;
    if (shop) {
      if (api.walker().z < 0.5 && Math.abs(api.walker().x) < 4) work();
      else leave();
    } else if (near && api.walker()) {
      api.interrupt();
      shop = near;
      outside = api.walker();
      room ??= interior();
      room.enter(shop.style);
      api.setWalker(new Walker(0, 3.15, 0));
      say(businesses[shop.style].name + " · Approach the counter");
    } else if (!api.walker()) api.exitCar();
    else say("Move closer to a shop door");
  }
  $("interact").onclick = interact;
  $("leaveRoom").onclick = () => {
    if (!api.paused()) leave();
  };
  $("endOrder").onclick = () => {
    $("orderDesk").hidden = true;
  };
  return {
    state,police,force,
    jobs(from){
      const pos=from??(shop?outside:api.walker()??vehicle);
      return businesses.map((b,style)=>({...b,style,meters:Math.round(distance(pos,nearestShop(town.shops,pos,style)))})).sort((a,b)=>a.meters-b.meters);
    },
    travel,
    accept,
    interact,
    leave,
    cancel() {
      ledger.cancel();
      progress = 0;
      wanted = -1;
      $("orderDesk").hidden = true;
    },
    get shop() {
      return shop;
    },
    get patrol() {
      return patrol;
    },
    get cars() {
      return trafficSim.cars;
    },
    blocked: trafficSim.blocked,
    arrived(target) {
      api.exitCar();
      walkTo(target);
    },
    // The interrogation room, while the player is in it.
    get cell() {
      return force.room;
    },
    draw(cam, third, time, pitch, look) {
      if (force.room) {
        force.room.draw(cam, third, time, pitch, look);
        return force.room.scene;
      }
      room.draw(api.walker(), cam, third, time, pitch, look);
      return room.scene;
    },
    update(dt, time, mph, day) {
      const w = api.walker();
      const event=police.update(dt,vehicle,mph,shop?outside:w,!!shop);
      force.update(dt,time,!shop && !force.room);
      patrol=trafficSim.update(dt,time,vehicle,shop?null:w,day,police.cruisers);
      if(event){say(event);lastEvent=event}
      const alert=$("patrolAlert"),message=police.instruction;
      if(alert.textContent!==message)alert.textContent=message;
      alert.hidden=!message;
      // Clear an old police notice once its message has run out.
      if(lastEvent && !message){
        const route=api.heading();
        if($("notice").textContent===lastEvent)say(route?"Driving to "+route:w?"On foot":"Free drive");
        lastEvent="";
      }
      document.body.classList.toggle("pursuit",!!police.unit && !force.room);
      near = null;
      let hint = "";
      if (shop) {
        const counter = w.z < 0.5 && Math.abs(w.x) < 4;
        hint = counter
          ? "Work · " +
            businesses[shop.style].role +
            " · $" +
            businesses[shop.style].pay
          : "Leave " + businesses[shop.style].name;
        if (!counter) $("orderDesk").hidden = true;
      } else if (w && !police.custody) {
        const n = nearestShop(town.shops, w);
        if (n && distance(n, w) < 5) {
          near = n;
          hint = "Enter " + businesses[n.style].name;
        }
      }
      const button = $("interact");
      button.hidden = !hint || !$("orderDesk").hidden || !$("phone").hidden;
      if (hint && button.textContent !== "F · " + hint)
        button.textContent = "F · " + hint;
      $("leaveRoom").hidden = !shop || !$("phone").hidden;
      const status =
        "$" +
        state.cash +
        (state.job === null ? "" : " · " + businesses[state.job].role) +
        (!w && patrol ? " · Patrol 55 mph" : "");
      if ($("cityStatus").textContent !== status)
        $("cityStatus").textContent = status;
    },
  };
}
