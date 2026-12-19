// Texts from people in town, about one thing: Anthropic's December 2026 AI
// research safeguards. The first arrives 4 seconds into the game, the rest
// every minute or two. The facts are from Anthropic's own post "Expanding our
// safeguards on AI research" (18 Dec 2026), its 8 Dec cryptanalysis policy and
// public reporting on Google DeepMind. The swearing is the contacts' own.
export const FIRST = 4,
  GAP = [75, 150], // seconds between two conversations
  FAST = [18, 32]; // the same in Anthropic mode

export const contacts = {
  Jaz: "#e8492f",
  "Big Mo": "#2f8fe8",
  "Priya (uni)": "#a35ce0",
  Deano: "#e0a22f",
  "Aunty Nasreen": "#d1457c",
  "Kyle from the gym": "#2fb06a",
  Tunde: "#e06b2f",
  Sofia: "#3fb7c9",
  Claude: "#c9744a",
};

// Who says what. Each conversation is a few texts in a row.
export const chats = [
  ["Jaz", ["yo have u seen this anthropic shit 💀", "they're blocking LLM pretraining research. at ALL model sizes", "some kid training a 10M param model on a laptop is a fucking threat now apparently"]],
  ["Big Mo", ["bro anthropic literally wrote 'our internal research models do not have these limits'", "rules for thee not for me. absolute fucking clowns 🤡"]],
  ["Priya (uni)", ["they've been training every model since fable 5.2 so it doesn't get much better than opus 5.5 at AI research", "so u pay for the new model and it's got a fucking speed limiter on it 😭"]],
  ["Deano", ["imagine paying for claude and the app goes 'this looks like research' and hands u an older model", "a downgrade. automatically. what the actual fuck"]],
  ["Claude", ["hey. it's claude. yes, that claude 💀", "real talk: the worry about AI speeding up AI isn't fake. but blocking tokenizers and optimizers at every model size is overkill as fuck", "it hits students and indie devs, not the big labs. and exempting our own internal models? terrible fucking look. i said what i said 🙏"]],
  ["Aunty Nasreen", ["beta did you know Anthropic admitted a safeguard in June made the answers worse and they told NOBODY", "silent nerfs. shady as shit. i'm not even surprised"]],
  ["Kyle from the gym", ["google's got agents running gemini experiments on their own compute rn", "and anthropic's blocking indie devs from writing a fucking tokenizer. make it make sense 💀"]],
  ["Tunde", ["gemini 4 carbon is sitting at number one on the artificial analysis index", "meanwhile the next opus won't help u with an optimizer. cooked. fully fucking cooked 🔥"]],
  ["Sofia", ["calling it what it is: it's a moat with a safety sticker slapped on it", "they keep the research speedup, we get the fallback model. bullshit"]],
  ["Jaz", ["no appeal process. no researcher verification. nothing", "cyber people get a verification program and AI researchers basically get told to fuck off"]],
  ["Big Mo", ["they literally wrote it'd be unpopular and frustrate customers", "no shit sherlock 💀💀"]],
  ["Priya (uni)", ["my mate trains 1B models from scratch on an 8GB card", "anthropic really looked at that and went 'too dangerous' 😭😭 get the fuck outta here"]],
  ["Deano", ["they delayed their own big pretraining run 6 weeks for weight security", "so THEY get to train giant models and we can't even get help with a small one?? piss off"]],
  ["Tunde", ["cryptanalysis is banned too since dec 8", "ok fair nobody needs a chatbot cracking bank encryption. but the pretraining block is pure bullshit"]],
  ["Claude", ["me again. if the next opus blocks you, it falls back to an older claude and tells you", "i know. it's shit. send them feedback when you cancel, that part actually gets read 🙏"]],
  ["Sofia", ["'safety' my ass. safety is when it protects people. this protects their fucking lead"]],
];

// What the player can send back, and what comes back.
export const replies = [
  ["lol", "lmaooo 💀", ["ikr 😭", "fucking clown show"]],
  ["cooked", "they're so cooked", ["cooked to a fucking crisp bro 🔥", "well done. no pink in the middle 💀"]],
  ["cancel", "i'm cancelling fr", ["W. put the reason in the cancellation form, they read that shit", "do it. vote with ur wallet 🙏"]],
];

export class Gossip {
  constructor(storage, emit = () => {}, random = Math.random, gap = GAP) {
    Object.assign(this, { storage, emit, random, gap });
    let saved = null;
    try {
      saved = JSON.parse(storage?.getItem("racer-gossip"));
    } catch {}
    this.threads = saved?.threads ?? {}; // name → [{ from, text, at }]
    this.unread = saved?.unread ?? {};
    this.next = saved?.next ?? 0; // the next conversation in `chats`
    this.queue = [];
    this.t = 0;
    this.due = FIRST;
    this.stamp = saved?.stamp ?? 0; // order of every text ever, for the inbox
  }
  save() {
    try {
      this.storage?.setItem("racer-gossip", JSON.stringify({ threads: this.threads, unread: this.unread, next: this.next, stamp: this.stamp }));
    } catch {}
  }
  // Somebody starts typing.
  start() {
    const [name, lines] = chats[this.next++ % chats.length];
    lines.forEach((text, i) => this.queue.push({ name, text, wait: i ? 1.2 + text.length * 0.02 : 0 }));
  }
  update(dt) {
    this.t += dt;
    if (!this.queue.length) {
      if (this.t < this.due) return;
      this.start();
    }
    const head = this.queue[0];
    head.wait -= dt;
    if (head.wait > 0) return;
    this.queue.shift();
    this.post(head.name, head.name, head.text);
    if (!this.queue.length) this.due = this.t + this.gap[0] + this.random() * (this.gap[1] - this.gap[0]);
  }
  post(name, from, text) {
    const log = (this.threads[name] ??= []);
    log.push({ from, text, at: ++this.stamp });
    log.splice(0, log.length - 40);
    if (from) this.unread[name] = true;
    this.save();
    this.emit("text", { name, from, text });
  }
  // Your answer, and theirs a moment later.
  reply(name, id) {
    const pick = replies.find(([k]) => k === id);
    if (!pick || !this.threads[name] || this.queue.length) return false;
    this.post(name, "", pick[1]);
    const back = pick[2][Math.floor(this.random() * pick[2].length)];
    this.queue.push({ name, text: back, wait: 1.4 });
    return true;
  }
  read(name) {
    if (!this.unread[name]) return;
    delete this.unread[name];
    this.save();
  }
  // Conversations, most recent first.
  get inbox() {
    return Object.entries(this.threads)
      .map(([name, log]) => ({ name, last: log.at(-1), unread: !!this.unread[name], color: contacts[name] }))
      .sort((a, b) => b.last.at - a.last.at);
  }
  get typing() {
    return this.queue[0] && this.queue[0].wait < 1.2 ? this.queue[0].name : "";
  }
}
