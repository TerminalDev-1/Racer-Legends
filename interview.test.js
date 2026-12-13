import test from "node:test";
import assert from "node:assert/strict";
import { Gears } from "./gears.js";
import { Interview, bank, brief, closes, comeback, endings, fits, read, spokenNumber } from "./interview.js";

const places = ["Marina", "Old Town", "North Pier", "Station Coffee"],
  roles = ["Barista", "Teller"];
const check = { reason: "Random check", places, roles };
const speeding = { ...check, reason: "Speeding", mph: 78 };
const chase = { ...check, reason: "Failing to stop", chased: true, seconds: 41 };

// Answer until the talk ends, always with the same kind of reply.
function play(facts, reply, place) {
  const talk = new Interview(facts, place);
  talk.open();
  const beats = [];
  while (beats.length < 40) {
    beats.push(talk.hear(typeof reply === "string" ? reply : reply(talk)));
    if (beats.at(-1).ending) break;
    assert.ok(beats.at(-1).next?.endsWith("?") || beats.at(-1).next, "keeps asking");
  }
  return { talk, beats, ending: beats.at(-1).ending };
}
const nice = (talk) => talk.chips()[0];

test("S stops the car, then reverses, and W goes forward again", () => {
  const g = new Gears();
  const run = (input, seconds) => {
    let pedal;
    for (let t = 0; t < seconds; t += 0.05) pedal = g.step(input, 0.05);
    return pedal;
  };
  assert.equal(run({ forward: true, stopped: false }, 1), "Drive");
  assert.equal(run({ back: true, stopped: false }, 1), "Brake");
  assert.equal(run({ back: true, stopped: true }, 0.2), "Brake");
  assert.equal(run({ back: true, stopped: true }, 0.5), "Reverse");
  assert.equal(run({ back: true, stopped: false }, 1), "Reverse");
  assert.equal(run({ forward: true, stopped: false }, 1), "Brake");
  assert.equal(run({ forward: true, stopped: true }, 0.1), "Drive");
});
test("pulling over for the police never slips into reverse", () => {
  const g = new Gears();
  g.step({ back: true, stopped: false }, 0.05);
  for (let i = 0; i < 100; i++)
    assert.equal(g.step({ back: true, stopped: true, wary: true }, 0.05), "Brake");
  g.step({ stopped: true, wary: true }, 0.05);
  assert.equal(g.step({ back: true, stopped: true, wary: true }, 0.05), "Reverse");
});
test("insults, swearing, threats and apologies are told apart", () => {
  for (const said of [
    "fuck you", "Fuck off, pig.", "f*** you", "you're a joke", "suck my dick", "your mom",
    "shut the fuck up", "go eat a donut", "you fat idiot", "get a real job", "kiss my ass", "stupid cop",
    "you're so fucking useless",
  ])
    assert.ok(read(said).rude, said);
  for (const said of [
    "holy shit i didn't see the sign", "damn", "what the fuck did i do", "that was fucking stupid, sorry",
    "i'm an idiot", "this is bullshit", "oh shit my bad",
  ]) {
    assert.ok(!read(said).rude, said);
    assert.ok(read(said).curse || read(said).said === "i'm an idiot", said);
  }
  for (const said of ["No, I'm going to the Marina", "It's my car", "I hit the brakes", "I ran because I panicked"]) {
    assert.ok(!read(said).rude && !read(said).curse && !read(said).threat, said);
  }
  assert.ok(read("i'll kill you").threat);
  assert.ok(read("i will punch your face").threat);
  assert.ok(read("sorry officer, my bad").sorry);
});
test("numbers are understood as digits and as words", () => {
  assert.equal(spokenNumber("about 80 i guess"), 80);
  assert.equal(spokenNumber("maybe seventy five"), 75);
  assert.equal(spokenNumber("sixty-five"), 65);
  assert.equal(spokenNumber("a hundred and twenty"), 120);
  assert.equal(spokenNumber("no idea"), undefined);
});
test("a stop is a conversation with several different questions", () => {
  for (const facts of [check, speeding, chase]) {
    const { talk, beats } = play(facts, nice);
    assert.ok(beats.length >= 3, facts.reason + " " + beats.length);
    assert.equal(new Set(talk.asked).size, talk.asked.length);
  }
});
test("answers are checked against what really happened", () => {
  const f = { ...speeding, trip: "Old Town", job: "Teller", record: "3 stops, 2 tickets", seen: true, seconds: 41 };
  const judge = (topic, said) => bank[topic].judge(read(said), f);
  assert.match(judge("trip", "to the marina").line, /GPS says Old Town/);
  assert.equal(judge("trip", "old town").verdict, "true");
  assert.match(judge("speed", "fifty five").line, /Radar says 78/);
  assert.equal(judge("speed", "like 80").verdict, "true");
  assert.equal(judge("record", "never, i'm clean").verdict, "lie");
  assert.equal(judge("record", "yeah twice").verdict, "true");
  assert.equal(judge("work", "i'm a barista").verdict, "lie");
  assert.match(judge("run", "i didn't see you").line, /41 seconds/);
  assert.equal(bank.record.judge(read("no, never"), { ...f, seen: false }).verdict, "true");
});
test("cussing the officer out always gets a reaction, then handcuffs", () => {
  for (const facts of [check, speeding]) {
    const { beats, ending } = play(facts, "fuck you");
    assert.deepEqual(beats.map((b) => b.mood), ["strike1", "strike2", "strike2"]);
    assert.equal(ending, "strikes");
  }
  const { beats, ending } = play(check, "i'll kill you");
  assert.equal(beats.length, 1);
  assert.equal(ending, "strikes");
});
test("swearing at nobody gets a remark, and only wears the officer down slowly", () => {
  const talk = new Interview(check);
  talk.open();
  const first = talk.hear("damn, nothing man, shit");
  assert.equal(first.mood, "curse");
  assert.equal(talk.strikes, 0);
});
test("rudeness adds questions and an apology takes a strike back", () => {
  const talk = new Interview(check);
  talk.open();
  talk.hear("get lost, pig");
  assert.ok(talk.plan.includes("attitude"));
  assert.equal(talk.strikes, 1);
  talk.hear("okay sorry, that was out of line");
  assert.equal(talk.strikes, 0);
});
test("dodging a question gets it asked again before moving on", () => {
  const talk = new Interview(speeding);
  talk.open();
  talk.hear("i'm late");
  assert.equal(talk.topic, "speed");
  const pressed = talk.hear("dunno");
  assert.equal(pressed.again, true);
  assert.equal(talk.topic, "speed");
  talk.hear("dunno");
  assert.equal(talk.topic, "trip");
  assert.equal(talk.refusals, 1);
});
test("a long chase always ends in handcuffs after questioning", () => {
  for (const reply of ["i'm late for work", "no", "(says nothing)"]) {
    const { beats, ending } = play({ ...chase, long: true }, reply);
    assert.equal(ending, "pursuit");
    assert.ok(beats.length >= 2);
  }
  // A short one does not, for someone who behaves.
  assert.equal(play(chase, nice).ending, "decide");
});
test("nobody polite and honest is ticketed or arrested at the window", () => {
  for (const facts of [check, speeding, { ...speeding, trip: "Old Town", record: "3 stops, 2 tickets" }, chase]) {
    const { talk, ending } = play(facts, nice);
    assert.equal(ending, "decide");
    assert.ok(!talk.options().includes("write_ticket"), facts.reason);
  }
});
test("an interrogation is longer, remembers everything and adds it up", () => {
  const facts = { ...chase, long: true, onFoot: true, dodged: ["roadblock"], trip: "Old Town" };
  const good = play(facts, nice, "cell");
  assert.equal(good.ending, "verdict");
  assert.ok(good.beats.length >= 7);
  assert.equal(good.talk.verdict().amount, 0);
  assert.ok(good.talk.asked.includes("dodge") && good.talk.asked.includes("foot"));

  const liar = play(facts, (t) => t.chips()[1], "cell");
  assert.ok(liar.talk.lies >= 3);
  assert.ok(liar.talk.verdict().amount >= 75);
  assert.match(liar.talk.verdict().say, /lies/);

  assert.equal(play(facts, "fuck you", "cell").ending, "strikes");
  assert.equal(play(facts, "i want a lawyer", "cell").ending, "lawyer");
});
test("every conversation ends, whatever is said", () => {
  for (const place of ["road", "cell"])
    for (const facts of [check, speeding, chase, { ...chase, long: true }])
      for (const said of ["what?", "(says nothing)", "ok", "no comment", "shit", "banana", "why?"])
        assert.ok(play(facts, said, place).ending, place + " " + said);
});
test("scripted lines pass the same checks as the model's", () => {
  for (const place of ["road", "cell"])
    for (const said of ["sorry", "fuck you", "shit", "why?", "dunno", "(says nothing)", "no comment", "yes sir", "ok"]) {
      const talk = new Interview(speeding, place);
      talk.open();
      const beat = talk.hear(said);
      for (const line of beat.lines) assert.ok(fits(line, beat.mood, said), beat.mood + ": " + line);
    }
  for (const [action, line] of Object.entries(endings.decide)) assert.ok(closes(action, line), line);
  assert.ok(!fits("Where are you going?", "plain"));
  assert.ok(!fits("You're free to go.", "plain"));
  assert.ok(!fits("You're not a nurse, you're a salesman.", "plain", "i drive an ice cream truck"));
  assert.ok(fits("A nurse. Good for you.", "plain", "i'm a nurse"));
  assert.ok(!closes("give_warning", "That's another ticket."));
});
test("officers know what time it is", () => {
  assert.match(new Interview({ ...check, hour: 23.4 }).open(), /^Evening/);
  assert.match(new Interview({ ...check, hour: 8 }).open(), /^Morning/);
});
test("comebacks fit the insult and count the strikes out loud", () => {
  assert.match(comeback("fuck you pig", 1), /Pig|Oink/);
  assert.match(comeback("shut up", 2), /handcuffs/);
  assert.match(comeback("i'll kill you", 1, true), /threaten/);
  const talk = new Interview(speeding);
  talk.open();
  assert.match(talk.hear("why are you stopping me?").line, /78 in a 55/);
  const b = talk.hear("eat shit");
  assert.ok(b.line.length > 10 && b.mood === "strike1");
});
test("long model answers are cut to their opening", () => {
  assert.equal(brief("Shoes. That's nothing to worry about. Let's go on. And on."), "Shoes. That's nothing to worry about.");
  assert.equal(brief("You didn't notice? That's on you. And another thing."), "You didn't notice? That's on you.");
  assert.equal(brief("Living with your mom. That's a lot."), "Living with your mom.");
  assert.equal(brief(""), "");
});
test("panic and honest mistakes are heard, and not mixed up with anything else", () => {
  for (const said of [
    "i panicked, i'm sorry", "oh my god i'm so nervous right now", "i got scared when i saw the lights", "i froze",
    "my wife is in labor", "this is kind of scary honestly", "i've never been pulled over, i'm shaking", "i freaked out",
  ])
    assert.ok(read(said).panic, said);
  for (const said of [
    "i didn't mean to go that fast", "honestly i didn't see the sign", "it was an accident", "i wasn't paying attention",
    "i didn't realize i was going that fast", "i lost track of my speed", "shit, i thought the limit was higher", "i did not intend to speed",
    "it wasn't on purpose", "i was vibing to the music and never looked down",
  ])
    assert.ok(read(said).mistake, said);
  for (const said of ["are you scared of me", "i'm not scared of you", "i did it on purpose", "i'm late for work", "don't panic officer", "fuck you, i panicked"])
    assert.ok(!read(said).panic && !read(said).mistake, said);
});
test("an honest mistake is met with kindness and costs nothing", () => {
  for (const said of ["i didn't mean to go that fast", "oh shit i'm so sorry, i didn't see the sign"]) {
    const talk = new Interview({ ...speeding, limit: 60 });
    talk.open();
    const beat = talk.hear(said);
    assert.equal(beat.mood, "mistake");
    assert.equal(talk.strikes + talk.curses, 0);
    assert.match(beat.next, /guess is fine/);
    assert.ok(talk.forgives);
  }
  // Far over the limit is still a fine, but with a warning and no hard feelings.
  const fast = new Interview({ ...speeding, limit: 60, mph: 140 });
  fast.open();
  fast.hear("i didn't realize how fast i was going");
  assert.ok(!fast.forgives && /warning/.test(fast.kindly));
});
test("a wrong guess is not a lie, a flat claim is", () => {
  const judge = (said) => bank.speed.judge(read(said), { ...speeding, limit: 60 }).verdict;
  assert.equal(judge("i think maybe 60?"), "plain");
  assert.equal(judge("i don't know, i wasn't looking"), "admit");
  assert.equal(judge("i was doing 55"), "lie");
  // An honest guess ends the question, also with a question mark.
  const talk = new Interview({ ...speeding, limit: 80, mph: 97 });
  assert.match(talk.open(), /97 in an 80/);
  talk.hear("sorry, i didn't notice");
  const guess = talk.hear("i think around 85 maybe?");
  assert.ok(!guess.again && /honest guess/.test(guess.line));
});
test("short panic is not treated as running from the police", () => {
  const panicked = play({ ...chase, long: true, seconds: 38 }, (t) => (t.topic === "run" ? "i panicked when i saw the lights" : t.chips()[0]));
  assert.equal(panicked.ending, "decide");
  assert.deepEqual(panicked.talk.options(), ["write_ticket"]);
  assert.equal(panicked.talk.charge, "Failure to stop");
  // Not after a long chase, on foot, with insults, or after a robbery.
  for (const extra of [{ seconds: 90 }, { onFoot: true }, { robbed: { name: "Kino", amount: 150 } }])
    assert.notEqual(play({ ...chase, long: true, seconds: 38, ...extra }, "i panicked").ending, "decide");
  // A siren can be missed for a few seconds, not for a minute.
  assert.equal(bank.run.judge(read("i didn't see you"), { seconds: 8 }).verdict, "admit");
  assert.equal(bank.run.judge(read("i didn't see you"), { seconds: 60 }).verdict, "lie");
});
test("coming clean takes a lie back", () => {
  const talk = new Interview({ ...speeding, limit: 60 });
  talk.open();
  talk.hear("i wasn't speeding");
  assert.equal(talk.lies, 1);
  assert.equal(talk.hear("okay, i lied, it was about 78").mood, "truth");
  assert.equal(talk.lies, 0);
});
test("the model's ear can only speak for the driver", () => {
  const hear = (said, tone) => {
    const talk = new Interview(speeding);
    talk.open();
    return talk.hear(said, tone).mood;
  };
  assert.equal(hear("this thing just takes off under me", "mistake"), "mistake");
  assert.equal(hear("my brain just shut off", "panic"), "panic");
  assert.equal(hear("this thing just takes off", "rude"), "plain");
  assert.equal(hear("fuck you", "panic"), "strike1");
  assert.equal(hear("i wasn't speeding", "mistake"), "caught");
});

test("a crash gets its own questions, and the evidence is the crash", () => {
  const crash = { ...check, reason: "Collision with another car, impact at 31", crash: { car: true, police: false, impact: 31, mph: 29 } };
  const { talk, ending } = play(crash, nice);
  assert.deepEqual(talk.asked.slice(0, 2), ["hurt", "crash"]);
  assert.equal(ending, "decide");
  assert.deepEqual(talk.options(), ["give_warning"]);
  assert.match(talk.kindly, /fine stands/);
  const liar = new Interview(crash);
  liar.open();
  liar.hear("I'm okay");
  assert.equal(liar.hear("what crash?").mood, "caught");
});
