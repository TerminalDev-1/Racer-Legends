import * as T from "three";
import { board } from "./countryside.js";
import { pedestrian } from "./pedestrian.js";
import { region, world, worlds, currency } from "./world.js";
import { departures, fare, desk, gate, aisle, entrance } from "./travel.js";
import { makeFlight, jet } from "./flight.js";

export function terminal(scene, ledger, wanted, say) {
  const flights = departures(ledger);
  const hall = new T.Group();
  scene.add(hall);
  hall.position.set(entrance, region === "uk" ? 0.085 : 0, aisle);
  const cube = new T.BoxGeometry();
  const materials = new Map();
  function box(color, x, y, z, w, h, l) {
    if (!materials.has(color))
      materials.set(color, new T.MeshStandardMaterial({ color, roughness: 0.37, metalness: 0.17 }));
    const mesh = new T.Mesh(cube, materials.get(color));
    mesh.position.set(x, y, z);
    mesh.scale.set(w, h, l);
    mesh.receiveShadow = true;
    hall.add(mesh);
    return mesh;
  }
  const steel = 0x2c4457,
    chalk = 0xe5e9e6,
    amber = 0xffb543;
  const face = -Math.PI / 2;
  box(0xb0bbc1, region === "uk" ? 16 : 14, -0.08, 0, region === "uk" ? 44 : 48, 0.18, 49);
  box(steel, 12, 7, 0, 42, 0.65, 41);
  box(chalk, 12, 6.55, 0, 42, 0.32, 41);
  box(steel, -0.1, 5.25, 0, 0.5, 2.6, 40);
  board(hall, world.code + "    /    TERMINAL  1", -0.39, 5.23, 0, 12, 1.8, face, "#10283d");
  board(hall, "↑   DEPARTURES     •     Tickets", -0.41, 3.76, 0, 6, 0.81, face, "#ffc340", "#102135");
  for (const side of [-1, 1]) {
    for (let i = 0; i < 7; i++) {
      const z = side * (4.5 + i * 2.5);
      box(0x28607a, 0, 2, z, 0.1, 4, 2.46);
      box(steel, -0.1, 2, z - 1.2, 0.2, 4, 0.12);
      box(0xe2ecec, -0.11, 1.4, z, 0.1, 0.13, 2.44);
    }
    box(steel, 16, 3, side * 10.5, 32, 6, 0.25);
    for (let x = -6; x <= 32; x += 6) {
      box(steel, x, 3.25, side * 8, 0.45, 6.5, 0.45);
      box(amber, x, 1, side * 8, 0.48, 0.42, 0.48);
    }
    for (let i = 0; i < 7; i++) {
      const x = 17.6 + i * 1.24;
      box(steel, x, 0.47, side * 6, 0.92, 0.19, 1);
      box(0x25577b, x, 0.99, side * 6.43, 0.92, 1, 0.15);
      box(steel, x, 0.24, side * 6, 0.15, 0.46, 0.62);
    }
    box(amber, 16, 0.021, side * 1.05, 31, 0.012, 0.08);
    for (let j = 0; j < 4; j++) {
      box(steel, 28 + j * 0.94, 1, side * 1.7, 0.08, 2, 0.08);
      box(amber, 28 + j * 0.94, 1.2, side * 1.7, 0.12, 0.13, 0.95).rotation.y = Math.PI / 2;
    }
  }
  for (let x = 1; x < 32; x += 2) {
    box(0x82959a, x, 0.02, 0, 0.018, 0.015, 21);
    box(0x9c7353, x, 6.22, 0, 0.25, 0.38, 21);
    if (x % 4 === 1) box(0xfff9d8, x, 6, 0, 0.16, 0.1, 17).material.emissive.setHex(0xffefd6);
  }
  for (let z = -10; z < 11; z += 2) box(0x82959a, 16, 0.019, z, 32, 0.015, 0.016);
  box(steel, 12, 0.55, -2.65, 3.8, 1.1, 1.3);
  box(chalk, 12, 1.15, -2.65, 4, 0.14, 1.5);
  box(amber, 12, 0.87, -1.98, 3.8, 0.09, 0.04);
  box(steel, 12, 1.46, -2.55, 0.89, 0.48, 0.1);
  board(hall, "01   /   Tickets", 12, 2.4, -3.2, 3, 0.65, face, "#ffbf3a", "#142437");
  board(hall, "GATE  A1     ↑", 27, 3.45, 0, 6, 1, face, "#13283b", "#ffcf49");
  board(hall, "←    Baggage     /     Exit", 2, 3.2, 0, 6, 0.85, -face, "#15314b");
  for (let i = -5; i <= 5; i++) box(steel, 32, 3, i * 2, 0.14, 6, 0.1);
  box(steel, 32, 0.4, 0, 0.24, 0.8, 20);
  box(steel, 32, 5, 0, 0.24, 0.15, 20);
  const plane = jet();
  plane.position.set(54, 3, -2);
  hall.add(plane);
  if (region !== "uk") box(0x747d84, 65, -0.14, 0, 70, 0.22, 170);
  else {
    const exhibit = plane.clone();
    exhibit.scale.setScalar(0.8);
    exhibit.rotation.y = 1.15;
    exhibit.position.set(660, 4.2, 806);
    scene.add(exhibit);
  }
  const people = Array.from({ length: 7 }, (_, i) =>
    pedestrian(hall, i === 0 ? "clerk" : i === 1 ? "" : "passenger" + i),
  );
  const modal = document.getElementById("departures"),
    ribbon = document.getElementById("boarding");
  let flight,
    boarding = 0,
    destination,
    boarded = false;
  function choose() {
    modal.replaceChildren();
    const title = document.createElement("h2");
    title.textContent = world.code + "    /    Departures";
    modal.append(title);
    for (const [key, city] of Object.entries(worlds)) {
      if (key === region) continue;
      const btn = document.createElement("button");
      btn.textContent = city.code + "     " + city.city + "   ·   " + currency + fare;
      btn.disabled = ledger.state.cash < fare;
      btn.onclick = () => {
        modal.close();
        if (!flights.buy(key, wanted())) return say("Unable to issue a ticket");
        say("Boarding pass issued  ·  Walk ahead to Gate A1");
      };
      modal.append(btn);
    }
    const close = document.createElement("button");
    close.textContent = ledger.state.cash < fare ? "Insufficient funds  ·  Close" : "Cancel";
    close.onclick = () => modal.close();
    modal.append(close);
    modal.showModal();
  }
  function spot(w) {
    if (!w || w.x < entrance - 1 || w.x > entrance + 31 || Math.abs(w.z - aisle) > 6) return "";
    if (flights.destination) return w.x > gate - 3 ? "Board for " + flights.destination.city : "";
    if (w.x >= desk - 4 && w.x <= desk + 4) return "Buy a ticket";
    return "";
  }
  function passengers(time) {
    const draw = (i, x, z, yaw, pose = "", moving = false) => {
      people[i](
        { x, z, yaw, pose, steps: time * 2, progress: 0, remaining: moving ? 1 : 0, offset: 0 },
        x < 32,
        time,
      );
    };
    draw(0, 12, -3.8, Math.PI, "waiting");
    for (let i = 1; i <= 3; i++) draw(i, 29 - i * 1.2 + boarding * 1.9, -1, face, "", boarding > 0);
    draw(4, 19, -6, Math.PI, "seated");
    draw(5, 21.4, 6, 0, "seated");
    const path = (time * 1.3) % 36;
    draw(6, 5 + Math.min(path, 36 - path), 3, path < 18 ? face : -face, "", true);
  }
  return {
    spot,
    get busy() {
      return boarded || modal.open;
    },
    interact(w) {
      if (!spot(w)) return false;
      w.stop();
      if (boarded || modal.open) return true;
      if (wanted()) say("Travel unavailable during a police response");
      else if (!flights.destination) choose();
      else if ((destination = flights.board(wanted()))) {
        boarded = true;
        document.body.classList.add("flying");
        w.yaw = face;
        say("Boarding  ·  Seat 4A");
      }
      return true;
    },
    update(pos, dt, time) {
      hall.visible = Math.hypot(pos.x - entrance, pos.z - aisle) < 425;
      if (hall.visible) passengers(time);
      if (!boarded) {
        ribbon.hidden = Math.hypot(pos.x - entrance, pos.z - aisle) > 36 || modal.open || !!spot(pos);
        const ticket = flights.destination;
        ribbon.textContent = ticket
          ? world.code + " → " + ticket.code + "    /    Gate A1    ·    Seat 4A"
          : Math.sin(pos.yaw) > 0
            ? "Arrivals   /   Exit to car park"
            : "Departures   /   Tickets at desk 01";
      }
    },
    get boarding() {
      return boarded;
    },
    frame(dt, w, renderer, time) {
      boarding += dt;
      ribbon.hidden = false;
      if (boarding < 3.7) {
        ribbon.textContent = "Boarding   /   " + world.code + " → " + worlds[destination].code;
        w.x += dt * 1.45;
        w.z += (aisle - w.z) * dt * 3;
        w.steps += dt * 2;
        w.remaining = 1;
        passengers(time + boarding);
        return false;
      }
      flight ??= makeFlight(worlds[destination]);
      if (flight(renderer, boarding - 3.7, ribbon) && flights.land(destination)) {
        sessionStorage.setItem("racer-world", destination);
        sessionStorage.setItem("racer-arrival", "1");
        location.reload();
      }
      return true;
    },
  };
}
