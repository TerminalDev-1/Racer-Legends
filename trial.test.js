import test from "node:test";
import assert from "node:assert/strict";
import { docket, offences, ENOUGH } from "./docket.js";
import { Trial, closest, manner, plea } from "./trial.js";

test("what the police charge for ends up on the docket, and a pile of it is enough", () => {
  const book = {},
    d = docket(book, () => {});
  for (const title of ["Speeding fine", "Careless driving", "Hitting a police car", "Leaving the scene", "Failure to stop", "Criminal damage, railing", "Robbery"]) d.add(title);
  d.add("Something else");
  assert.deepEqual(book.docket.map((o) => o.kind), ["speeding", "careless", "cruiser", "leaving", "fleeing", "railing", "robbery"]);
  d.clear();
  for (let i = 0; i < ENOUGH - 1; i++) d.add("Speeding fine", "61 mph in a 40 zone");
  assert.equal(d.enough, false);
  d.add("Speeding fine");
  assert.equal(d.enough, true);
  assert.deepEqual(d.charges, [{ kind: "speeding", times: 8, detail: "61 mph in a 40 zone" }]);
});
const charges = Object.keys(offences).map((kind) => ({ kind, times: 1, detail: "" }));
test("the right argument clears a count, the wrong one never does", () => {
  for (let number = 0; number < 4; number++)
    for (const charge of charges) {
      const t = new Trial({ charges: [charge], number });
      assert.equal(new Set(t.count.options).size, 3);
      assert.ok(!t.count.evidence.includes("{"));
      for (const option of t.count.options) {
        t.plead(false);
        assert.equal(t.argue(option), option === t.count.gap);
        assert.equal(t.sentence().free, option === t.count.gap);
      }
    }
});
test("counsel respond to each choice even when the buttons rotate, and judges address the evidence", () => {
  const hints = new Set();
  for (const charge of charges) {
    for (const number of [0, 1]) {
      const t = new Trial({ charges: [charge], number });
      const rotated = new Trial({ charges: [charge], number: number + 2 });
      assert.ok(t.count.hint);
      hints.add(t.count.hint);
      const exchanges = t.count.options.map((choice) => {
        t.plead(false);
        rotated.plead(false);
        t.argue(choice);
        rotated.argue(choice);
        assert.deepEqual(t.exchange, rotated.exchange);
        for (const line of Object.values(t.exchange)) assert.ok(line?.trim());
        return t.exchange;
      });
      assert.equal(new Set(exchanges.map((e) => e.defender)).size, 3);
      assert.equal(new Set(exchanges.map((e) => e.prosecutor)).size, 3);
      if (t.minor) {
        assert.equal(new Set(exchanges.map((e) => e.judge)).size, 2);
        const jury = new Trial({ charges: [charge, { kind: "robbery", times: 1 }], number });
        jury.plead(false);
        jury.argue(jury.count.gap);
        assert.ok(jury.exchange.judge);
        assert.ok(!exchanges.some((e) => e.judge === jury.exchange.judge));
      }
    }
  }
  assert.equal(hints.size, 21);
});
test("pleading guilty is cheaper than losing, and manners count", () => {
  const run = (guilty, tone = "silent") => {
    const t = new Trial({ charges: [{ kind: "robbery", times: 2, detail: "North Bank" }, { kind: "speeding", times: 3 }] });
    do {
      t.plead(guilty);
      if (!guilty) t.argue(t.count.options.find((o) => o !== t.count.gap));
    } while (t.next());
    t.speak(tone);
    return t.sentence();
  };
  assert.ok(run(true).nights < run(false).nights);
  assert.ok(run(true).amount < run(false).amount);
  assert.equal(run(false, "sorry").nights, run(false).nights - 1);
  assert.equal(run(false, "insult").nights, run(false).nights + 2);
  assert.deepEqual(run(false), run(false));
  const small = new Trial({ charges: [{ kind: "speeding", times: 1 }] });
  small.plead(true);
  assert.deepEqual(small.sentence(), { nights: 0, amount: 40, free: false });
});
test("answers in your own words are understood", () => {
  const t = new Trial({ charges: [{ kind: "railing", times: 1 }] });
  assert.equal(closest("the council knew it was rusted", t.count.options), t.count.gap);
  assert.equal(closest("banana", t.count.options), null);
  assert.equal(plea("I'm not guilty, your honour"), "Not guilty");
  assert.equal(plea("yeah guilty"), "Guilty");
  assert.equal(manner("I'm really sorry"), "sorry");
  assert.equal(manner("nice wig, clown"), "insult");
});
