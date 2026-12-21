// A driver for trying out the events in the page, in development only:
//   const { drive } = await import("/tests/driver.js"); drive(60)
// It presses the same keys a player would, so whatever it can do, they can.
const angle = (a) => Math.atan2(Math.sin(a), Math.cos(a));
const held = new Set();
const key = (code, on) => {
  if (on === held.has(code)) return;
  on ? held.add(code) : held.delete(code);
  dispatchEvent(new KeyboardEvent(on ? "keydown" : "keyup", { code, bubbles: true }));
};
export const tap = (code) => {
  dispatchEvent(new KeyboardEvent("keydown", { code, bubbles: true }));
  dispatchEvent(new KeyboardEvent("keyup", { code, bubbles: true }));
};
// `skill` 1 brakes as late as the car can, less leaves room.
export async function drive(seconds, { skill = 0.88, rate = 30, until = () => false } = {}) {
  const { game } = window,
    { events } = game.games,
    log = { hits: 0, off: 0 };
  const { through } = await import("/events.js");
  let path = null,
    age = 0;
  for (let i = 0; i < seconds * rate; i++) {
    const { run } = events,
      me = game.vehicle,
      v = game.speed * 0.44704;
    if (!run || run.stage === "over" || until(run)) break;
    let aim, goal;
    if (run.road) {
      const { road } = run,
        at = Math.round((run.s + run.origin) / road.step),
        n = road.pts.length,
        wrap = (k) => (road.loop ? ((k % n) + n) % n : Math.min(n - 1, k));
      aim = road.pick(at + 2 + Math.round((v * 0.42) / road.step));
      goal = run.plan[wrap(at + 2)] * skill;
      log.off = Math.max(log.off, run.off);
    } else {
      const gate = run.event.kind === "smash" ? run.props.filter((p) => !p.down).sort((a, b) => Math.hypot(a.x - me.x, a.z - me.z) - Math.hypot(b.x - me.x, b.z - me.z))[0] : run.gates[run.gate];
      if (!gate) break;
      if (gate.stop) {
        if (!path || path.gate !== gate || (age += 1) > 40) {
          age = 0;
          path = { gate, road: through({ x: me.x, z: me.z, yaw: me.yaw }, [gate]) };
        }
        const { road } = path;
        let s0 = 0,
          least = 1e9;
        for (let s = 0; s < Math.min(90, road.length); s += 2) {
          const p = road.at(s),
            d = Math.hypot(p.x - me.x, p.z - me.z);
          if (d < least) (least = d), (s0 = s);
        }
        aim = road.at(Math.min(road.length, s0 + 7 + v * 0.45));
        const far = Math.hypot(gate.x - me.x, gate.z - me.z),
          ahead = road.at(Math.min(road.length, s0 + 26)),
          bend = Math.abs(angle(Math.atan2(me.x - ahead.x, me.z - ahead.z) - me.yaw));
        goal = far < 6.5 ? 0 : Math.min(bend > 0.35 ? 9 : 27, Math.sqrt(2 * 5.5 * Math.max(0, road.length - s0 - 3)) + 1.5);
      } else {
        aim = gate;
        goal = 9;
      }
    }
    const turn = angle(Math.atan2(me.x - aim.x, me.z - aim.z) - me.yaw);
    key("KeyA", turn > 0.02);
    key("KeyD", turn < -0.02);
    key("KeyW", v < goal - 0.4);
    key("KeyS", v > goal + 1.2);
    game.step(1 / rate, rate);
    if (game.motion) log.hits++;
    if (i % 200 === 0) await new Promise((r) => setTimeout(r));
  }
  for (const code of [...held]) key(code, false);
  const { run } = events;
  return { ...log, stage: run?.stage, time: run?.time, gate: run?.gate, of: run?.gates.length, place: run?.place, hit: run?.hits, bumps: run?.bumps, targets: run?.targets, result: run?.result, rivals: run?.rivals.map((r) => Math.round(r.s)), s: run?.s && Math.round(run.s) };
}
