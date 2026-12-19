import { test } from "node:test";
import assert from "node:assert/strict";
import { chat, stealable, fist } from "./street.js";

test("people answer for the situation, and the same person says the same thing", () => {
  assert.equal(chat({ id: 4 }), chat({ id: 4 }));
  assert.match(chat({ id: 1, mode: "criminal" }), /mask|trouble|away/i);
  assert.match(chat({ id: 1, mode: "police" }), /officer|car/i);
  assert.match(chat({ id: 2, scared: true }), /saw what you did|touch/i);
  assert.match(chat({ id: 2, wanted: true }), /news|police/i);
  assert.match(chat({ id: 5, times: 3 }), /enough|go/i);
  assert.notEqual(chat({ id: 5, times: 1 }), chat({ id: 5 }));
  assert.ok(!chat({ id: 7, city: "Lahore" }).includes("{city}"));
  // Somebody talks about the rain when it is raining.
  assert.match(chat({ id: 3, weather: "Rain", hour: 13 }), /chucking|umbrella/i);
});

test("only a stopped, ordinary car in reach can be broken into", () => {
  const me = { x: 0, z: 0 };
  const car = (o) => ({ id: 1, x: 2, z: 0, speed: 0, ...o });
  assert.equal(stealable([car()], me).car.id, 1);
  assert.equal(stealable([car({ speed: 9 })], me), null);
  assert.equal(stealable([car({ police: true })], me), null);
  assert.equal(stealable([car({ taken: true })], me), null);
  assert.equal(stealable([car({ x: 8 })], me), null);
  assert.equal(stealable([car({ id: 2, x: 3 }), car({ id: 3, x: 1.5 })], me).car.id, 3);
});

test("a punch lands in front of whoever throws it", () => {
  const p = fist({ x: 0, z: 0, yaw: 0 });
  assert.ok(Math.abs(p.x) < 1e-9 && p.z < 0);
  const q = fist({ x: 0, z: 0, yaw: Math.PI / 2 });
  assert.ok(q.x < 0 && Math.abs(q.z) < 1e-9);
});
