import {fare} from "./travel.js";
import { currency, money, world, worlds } from "./world.js";
import {tripReporter,routeRequest,meters,duration} from "./copilot.js";
import {speechOrder,normalizedSpeech} from "./speech.js";
import { shortcut, sky, compound, wishes } from "./intent.js";
import { DEALER, HOME, JEWELER, businesses, nearestShop, venue, venues } from "./career.js";
import { models } from "./models.js";
import { carCard } from "./cardesk.js";
import { companion, hiring } from "./companion.js";
import { phrase } from "./minds.js";
import { places, zone } from "./navigation.js";
import { forSale, houseById } from "./houses.js";
import { command } from "./commands.js";
import { anthropic, criminal, onDuty } from "./mode.js";
import { roast, nextRoast } from "./roast.js";
import { Gossip, FAST, GAP, contacts, replies as comebacks } from "./gossip.js";
import { STRANGER } from "./escape.js";
import { voiceBusy } from "./voices.js";

const $ = (id) => document.getElementById(id);
export function apps(act, life, api, show) {
  const { state } = life;
  const tools = new Map();
  const messages = $("messages"),
    field = $("askText");
  let waiting = false,
    speaking = false;
  function add(parent, tag, text, css = "") {
    const el = document.createElement(tag);
    el.textContent = text;
    el.className = css;
    parent.append(el);
    return el;
  }
  function close() {
    show(false);
  }
  function page(name) {
    if (name !== "nova") api.mic.cancelAssistant();
    for (const screen of document.querySelectorAll(".appScreen"))
      screen.hidden = screen.id !== name;
    $("pageTitle").textContent = {
      home: world.city,
      nova: "Ara",
      maps: "Maps",
      jobs: criminal ? "Scores" : onDuty ? "Duty" : "Jobs",
      wallet: "Wallet",
      cars: "Cars",
      homes: "Homes",
      events: "Events",
      news: "RLN News",
      texts: "Messages",
    }[name];
    $("goHome").style.visibility = name === "home" ? "hidden" : "visible";
    if (name === "jobs" && onDuty) {
      const list = $("jobs"),
        { beat } = life.shift,
        { arrests, tickets, warnings, complaints, escaped } = state.duty;
      list.replaceChildren();
      add(list, "h2", "Your shift");
      add(list, "p", arrests + " arrested · " + tickets + " ticketed · " + warnings + " warned · " + escaped + " got away · " + complaints + (complaints === 1 ? " complaint" : " complaints"));
      for (const c of beat.suspects) {
        const btn = add(list, "button", "", "shift"),
          title = add(btn, "div", beat.label(c));
        add(title, "span", meters(c.away));
        add(btn, "b", "Go");
        btn.onclick = () => {
          beat.aim = c;
          close();
        };
      }
      return;
    }
    if (name === "jobs" && criminal) {
      const list = $("jobs");
      list.replaceChildren();
      add(list, "h2", "Worth a visit");
      add(list, "p", "Everything in the bag is yours once the police have lost you. Every police car knows the mask.");
      for (const score of life.scores()) {
        const btn = add(list, "button", "", "shift"),
          title = add(btn, "div", score.name);
        add(title, "span", meters(score.meters) + (score.closed ? " · Already done" : ""));
        add(btn, "b", currency + score.worth.toLocaleString("en"));
        btn.onclick = () => {
          close();
          life.travel(score.style);
        };
      }
      return;
    }
    if (name === "jobs") {
      const list = $("jobs");
      list.replaceChildren();
      add(list, "h2", state.job === null ? "Open shifts" : "Your shift");
      add(
        list,
        "p",
        "Choose a job to travel there. Press F at the door, then at the counter. Fill three requests to get paid.",
      );
      businesses.forEach(({ role, name, pay }, style) => {
        if (state.job !== null && state.job !== style) return;
        const btn = add(
          list,
          "button",
          "",
          state.job === style ? "shift current" : "shift",
        );
        const title = add(btn, "div", role);
        add(title, "span", name + (state.job === style ? " · Directions" : ""));
        add(btn, "b", currency + pay);
        btn.onclick = () => {
          close();
          if (state.job === style) life.travel(style);
          else life.accept(style);
        };
      });
      if (state.job !== null)
        add(list, "button", "Leave shift", "quit").onclick = () => {
          life.cancel();
          page("jobs");
        };
    }
    if (name === "cars") {
      const list = $("cars"),
        was = list.scrollTop;
      list.replaceChildren();
      if (onDuty) return void add(list, "p", "On duty you drive the Interceptor. It belongs to the station, so it is not for sale and neither is anything else.");
      add(list, "p", "Your cars come to wherever you are. New ones are at Legends Motors.");
      const rank = (m) => (life.garage.current === m ? 2 : +life.garage.owns(m.id)); // yours on top
      for (const model of [...models].sort((a, b) => rank(b) - rank(a)))
        list.append(
          carCard(model, life.garage, {
            cash: state.cash,
            full: false,
            take(id) {
              if (life.swap(id)) close();
            },
            color(id, i) {
              life.paint(id, i);
              page("cars");
            },
            visit() {
              close();
              life.travel(DEALER);
            },
          }),
        );
      list.scrollTop = was;
    }
    if (name === "homes") homeListings();
    if (name === "events") eventList();
    if (name === "news") headlines();
    if (name === "texts") {
      // From the home screen it opens on the inbox, from a banner on that conversation.
      thread = jump;
      jump = null;
      renderTexts();
    }
    if (name === "wallet") {
      const list = $("wallet");
      list.replaceChildren();
      const card = add(list, "div", "", "walletCard");
      add(card, "span", world.city + " · City account");
      add(card, "b", money(state.cash));
      add(
        card,
        "span",
        state.shifts + " shifts · " + state.tickets + " tickets",
      );
      add(list, "h2", "Recent activity");
      if (!state.history.length)
        add(list, "p", "Start a shift in Jobs to earn your first paycheck.");
      for (const item of state.history) {
        const row = add(list, "div", item.title, "receipt");
        add(
          row,
          "b",
          (item.amount < 0 ? "−" : "+") + currency + Math.abs(item.amount),
        );
      }
    }
    if (name === "nova") {
      messages.scrollTop = messages.scrollHeight;
      $("novaButton").classList.remove("unread");
    }
  }
  // Houses for sale in Kingston, and the ones you already own. Buying one makes
  // it home and the car drives you straight there.
  function homeListings() {
    const list = $("homes"),
      was = list.scrollTop,
      houses = life.houses;
    list.replaceChildren();
    if (world.code !== "LHR") return void add(list, "p", "Kingston Homes only sells houses in Kingston upon Thames. Fly home to buy one.");
    const now = houses.current;
    const card = add(list, "div", "", "walletCard homeCard");
    add(card, "span", "You live at");
    add(card, "b", now ? now.address : "No house yet");
    add(card, "span", now ? now.hood + " · " + now.bedrooms + " bedrooms" : "Pick one below");
    if (now) {
      const back = add(list, "button", "Take me home", "shift current");
      back.onclick = () => {
        close();
        life.travel(HOME);
      };
    }
    const owned = state.houses.map(houseById).filter(Boolean);
    if (owned.length > 1) {
      add(list, "h2", "Your houses");
      for (const h of owned) {
        const btn = add(list, "button", "", "shift" + (h.id === state.home ? " current" : "")),
          title = add(btn, "div", h.address);
        add(title, "span", h.hood + (h.id === state.home ? " · You live here" : " · Move in"));
        add(btn, "b", h.id === state.home ? "Home" : "Go");
        btn.onclick = () => {
          houses.live(h.id);
          close();
          life.goToHouse();
        };
      }
    }
    add(list, "h2", "For sale");
    add(list, "p", "Elmwood has family houses with gardens, south of the airport. Coombe Hill has big detached houses up north. Buy one and the car takes you there.");
    for (const h of forSale()) {
      const mine = houses.owns(h.id),
        short = h.price - state.cash;
      const btn = add(list, "button", "", "shift house" + (mine ? " current" : "")),
        title = add(btn, "div", h.address);
      add(title, "span", h.hood + " · " + h.bedrooms + " bedrooms" + (mine ? " · Yours" : short > 0 ? " · " + currency + short.toLocaleString("en") + " short" : ""));
      add(btn, "b", mine ? "Yours" : currency + h.price.toLocaleString("en"));
      btn.disabled = !mine && short > 0;
      btn.onclick = () => {
        if (mine) houses.live(h.id);
        else if (!life.buyHouse(h.id)) return page("homes");
        close();
        life.goToHouse();
      };
    }
    list.scrollTop = was;
  }
  // Everything there is to do in this life, the closest place first.
  function eventList() {
    const list = $("events"),
      games = api.games(),
      me = api.position(),
      away = (n) => Math.hypot(n.x - me.x, n.z - me.z);
    list.replaceChildren();
    const row = (n, lines, medals) => {
      const btn = add(list, "button", "", "shift place"),
        title = add(btn, "div", n.name);
      for (const line of lines) add(title, "span", line);
      const discs = add(btn, "div", "", "discs");
      for (const m of medals) add(discs, "i", "", m || "none").title = m ? m + " medal" : "No medal yet";
      add(btn, "b", meters(away(n)));
      btn.onclick = () => {
        close();
        act({ mode: "Navigate", destination: n.name });
      };
    };
    if (games.supplies.length) {
      add(list, "p", "Five places in the south help you get away. Each one needs a while before it works again.");
      for (const s of [...games.supplies].sort((a, b) => away(a) - away(b))) row(s, [s.title + (s.wait ? " · Ready in " + Math.ceil(s.wait) + " s" : "")], []);
      return;
    }
    const { nodes, best } = games.events,
      won = Object.values(best).filter((b) => b.medal).length,
      total = nodes.flatMap((n) => n.list).filter((e) => e.kind !== "ride").length;
    add(list, "p", won + " of " + total + " medals. Park on the ring at a place and press F.");
    for (const n of [...nodes].sort((a, b) => away(a) - away(b)))
      row(n, n.list.map((e) => e.title), n.list.filter((e) => e.kind !== "ride").map((e) => best[e.id]?.medal));
  }
  // Live television on top, everything that happened underneath.
  function headlines() {
    const list = $("news");
    $("gps").classList.remove("unread");
    if (!list.children.length) {
      add(list, "div", "", "tvSet").append(life.tv.air);
      add(list, "p", "", "tvSays");
      add(list, "h2", "Top stories");
      add(list, "div", "", "stories");
    }
    const rows = list.lastElementChild;
    rows.replaceChildren();
    for (const story of life.news.rundown) {
      const row = add(rows, "div", "", "story"),
        photo = life.tv.picture(story);
      if (photo) {
        const img = add(row, "img", "");
        img.alt = "";
        img.src = photo.toDataURL("image/jpeg", 0.8);
      }
      const text = add(row, "div", "");
      add(text, "span", story.kicker + (story.clock ? " · " + story.clock : ""));
      add(text, "b", story.headline);
      add(text, "p", story.text);
    }
  }
  let lastTyping = "";
  // Texts: an inbox of conversations, and one conversation at a time.
  let thread = null,
    jump = null;
  const gossip = new Gossip(globalThis.localStorage, (name, data) => {
    if (name !== "text" || !data.from) return;
    const open = !$("phone").hidden && !$("texts").hidden;
    if (open) {
      if (thread === data.name) gossip.read(data.name);
      renderTexts();
    } else {
      document.querySelector('.apps [data-page="texts"]')?.classList.add("unread");
      $("gps").classList.add("unread");
      toast(data.name, data.text);
    }
    life.force?.sound?.ding?.();
  }, Math.random, anthropic ? FAST : GAP);
  // Anthropic mode: Ara rants on her own, about every 50 seconds.
  let rant = 12;
  let toastTimer = 0;
  function toast(name, text) {
    const el = $("textToast");
    el.querySelector(".avatar").textContent = name[0];
    el.querySelector(".avatar").style.background = contacts[name] ?? "#5a6b80";
    el.querySelector("b").textContent = name;
    el.querySelector(".toastText").textContent = text;
    el.hidden = false;
    document.body.classList.add("texting");
    el.classList.remove("in");
    void el.offsetWidth;
    el.classList.add("in");
    el.onclick = () => {
      el.hidden = true;
      document.body.classList.remove("texting");
      jump = name;
      show(true, "texts");
    };
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => {
      el.hidden = true;
      document.body.classList.remove("texting");
    }, 5500);
  }
  function avatar(parent, name, color) {
    const a = add(parent, "span", name === STRANGER ? "?" : name[0], "avatar");
    a.style.background = color ?? "#5a6b80";
    return a;
  }
  function renderTexts() {
    const log = $("textLog"),
      replies = $("textReplies"),
      esc = life.escape;
    log.replaceChildren();
    replies.replaceChildren();
    $("pageTitle").textContent = thread ?? "Messages";
    if (thread === null) return inbox(log);
    if (thread !== STRANGER) return conversation(log, replies);
    document.querySelector('.apps [data-page="texts"]')?.classList.remove("unread");
    if (!esc.log.length && !esc.typing) {
      add(log, "p", "No messages yet. If the heat gets too high, you have a contact.", "textEmpty");
    }
    let lastFrom = null;
    for (const m of esc.log) {
      const mine = !m.from;
      if (!mine && m.from !== lastFrom) add(log, "small", m.from, "textFrom");
      lastFrom = m.from;
      add(log, "p", m.text, mine ? "msg mine" : "msg");
    }
    if (esc.typing) {
      if (esc.typing !== lastFrom) add(log, "small", esc.typing, "textFrom");
      add(log, "p", "typing…", "msg typing");
    }
    lastTyping = esc.typing;
    log.scrollTop = log.scrollHeight;
    for (const [id, label] of esc.replies) {
      const btn = add(replies, "button", label, "textReply");
      btn.onclick = () => {
        esc.send(id);
        renderTexts();
        if (id === "show") page("maps");
        else if (id === "pickup") close();
      };
    }
  }
  function inbox(log) {
    $("gps").classList.remove("unread");
    const rows = [...gossip.inbox];
    const esc = life.escape,
      last = esc.log.at(-1);
    // The stranger stays on top: that one can get you out of the country.
    rows.unshift({
      name: STRANGER,
      last: { from: last ? last.from : STRANGER, text: esc.typing ? "typing…" : last?.text ?? "If the heat gets too high, text me." },
      unread: !!esc.typing || (!!last?.from && !seenStranger),
    });
    if (!rows.some((r) => r.unread)) document.querySelector('.apps [data-page="texts"]')?.classList.remove("unread");
    for (const row of rows) {
      const item = add(log, "button", "", "thread" + (row.unread ? " unread" : ""));
      avatar(item, row.name, row.color);
      const body = add(item, "span", "", "threadBody");
      add(body, "b", row.name);
      add(body, "span", (row.last.from ? "" : "You: ") + row.last.text, "threadLast");
      item.onclick = () => {
        thread = row.name;
        if (row.name === STRANGER) seenStranger = true;
        else gossip.read(row.name);
        renderTexts();
      };
    }
  }
  let seenStranger = !life.escape.log.at(-1)?.from;
  function conversation(log, replies) {
    gossip.read(thread);
    for (const m of gossip.threads[thread] ?? []) add(log, "p", m.text, m.from ? "msg" : "msg mine");
    if (gossip.typing === thread) add(log, "p", "typing…", "msg typing");
    lastTyping = gossip.typing;
    log.scrollTop = log.scrollHeight;
    if (thread === "Claude" || gossip.queue.length) return;
    for (const [id, label] of comebacks) {
      const btn = add(replies, "button", label, "textReply");
      btn.onclick = () => {
        gossip.reply(thread, id);
        renderTexts();
      };
    }
  }
  life.os.change = () => {
    if (!$("phone").hidden && !$("news").hidden) headlines();
  };
  life.os.text = (data) => {
    if (data?.from) seenStranger = !$("phone").hidden && !$("texts").hidden && thread === STRANGER;
    if (!$("phone").hidden && !$("texts").hidden) renderTexts();
    else if (data?.from) document.querySelector('.apps [data-page="texts"]')?.classList.add("unread");
  };
  if (criminal || onDuty) document.querySelector('.apps [data-page="jobs"]').lastChild.textContent = criminal ? "Scores" : "Duty";
  for (const el of document.querySelectorAll("[data-page]"))
    el.onclick = () => page(el.dataset.page);
  $("homeLine").onclick = () => page("home");
  // Inside a conversation, back goes to the inbox first.
  $("goHome").onclick = () => {
    if (!$("texts").hidden && thread !== null) {
      thread = null;
      renderTexts();
    } else page("home");
  };
  for (const app of ["maps", "wallet", "jobs", "cars", "news", "texts"])
    tools.set("open " + app, () => page(app));
  tools.set("enter building", () => {
    close();
    life.interact();
  });
  tools.set("leave building", () => {
    close();
    life.leave();
  });
  tools.set("go to work", () => {
    if (state.job === null) page("jobs");
    else {
      close();
      life.travel(state.job);
    }
  });
  for (const [i, b] of businesses.entries()) {
    tools.set("go to " + b.name.toLowerCase(), () => {
      close();
      life.travel(i);
    });
    tools.set("work as " + b.role.toLowerCase(), () => {
      if (state.job !== null && state.job !== i) page("jobs");
      else {
        close();
        life.accept(i);
      }
    });
  }
  for (const v of venues)
    tools.set("go to " + v.name.toLowerCase(), () => {
      close();
      life.travel(v.style);
    });
  tools.set("go to home", () => {
    close();
    life.travel(HOME);
  });
  function run(order) {
    if (order.mode === "Phone") {
      page("maps");
      return;
    }
    if (order.mode === "Off") {
      if (api.mic.active()) $("voice").click();
      return;
    }
    close();
    act(order);
  }
  for (const t of [
    ...Object.keys(places).map((n) => "go to " + n.toLowerCase()),
    "make it rain",
    "make it clear",
    "sunset",
    "day",
    "night",
    "fog",
    "storm",
    "stop",
    "boost",
    "turn left",
    "turn right",
    "lights on",
    "lights off",
    "get in",
    "get out",
    "horn",
    "first person",
    "third person",
    "cancel route",
    "pause",
    "resume",
    "walk",
    "run",
  ]) {
    const order = command(t);
    if (order) tools.set(t, () => run(order));
  }
  function bubble(text, mine = false) {
    const el = add(messages, "p", text, mine ? "mine" : "");
    messages.scrollTop = messages.scrollHeight;
    return el;
  }
  const live = $("novaLive");
  const agent = companion();
  const turns = []; // the last things said, so a "why?" makes sense to her
  let hideTimer, lastJob, offer, request, engine = false, ticked = 0,
    asked = 0, // until when an answer to Ara's question may come in
    warned = 0,
    clean = 0; // metres since the last ticket
  // One message from Ara, in the chat and in the caption on screen. `write`
  // shows the words as they come in, and the voice follows sentence by sentence.
  function line(aloud) {
    const el = bubble("");
    el.classList.add("typing");
    while (messages.children.length > 60) messages.firstElementChild.remove();
    let told = "",
      open = false;
    function write(text) {
      el.textContent = text;
      messages.scrollTop = messages.scrollHeight;
      $("novaLiveText").textContent = text;
      if (text && !open) {
        open = true;
        offer = null;
        $("novaOffer").hidden = true;
        clearTimeout(hideTimer);
        // The chat already shows it when it is open.
        live.hidden = !$("phone").hidden && !$("nova").hidden;
        live.classList.remove("in");
        void live.offsetWidth;
        live.classList.add("in");
        if ($("phone").hidden || $("nova").hidden) $("novaButton").classList.add("unread");
      }
      const ready = (text.match(/.*?[.!?…]+(?=\s|$)/g) ?? []).join("");
      if (aloud && ready.length > told.length && ready.startsWith(told)) {
        api.speak(ready.slice(told.length).trim(), "nova", { more: !!told });
        told = ready;
      }
    }
    return {
      el,
      write,
      end(text, next) {
        if (!text.startsWith(told)) told = "";
        el.classList.remove("typing");
        write(text);
        if (aloud && text.length > told.length) api.speak(text.slice(told.length).trim(), "nova", { more: !!told });
        agent.heard();
        asked = /\?\s*$/.test(text) ? performance.now() + 20000 : 0;
        offer = next;
        if (next) {
          $("novaOffer").textContent = next.label;
          $("novaOffer").hidden = false;
          add(messages, "button", next.label, "proposal").onclick = next.run;
          messages.scrollTop = messages.scrollHeight;
        }
        hideTimer = setTimeout(() => (live.hidden = true), (next ? 7000 : 3200) + text.length * 48);
      },
    };
  }
  function announce(text, aloud = true, next) {
    // Small talk makes room for anything that matters.
    if (request?.tell) drop();
    line(aloud).end(text, next);
  }
  $("novaOffer").onclick = () => offer?.run();
  // What Ara knows about the player at this moment.
  function snapshot() {
    const { weather, onFoot, speed, route, remaining } = api.state();
    return [
      world.city + ", " + world.country + ", local places " + world.sights.join(", ") + ", " + world.river,
      life.shop ? "inside " + (life.shop.style === HOME ? "home" : venue(life.shop.style).name) : onFoot ? "on foot" : "in the " + life.garage.current.name,
      ...(onFoot ? [] : [speed ? speed + " mph" : "parked"]),
      ...weather.split("·").map((v) => v.trim().toLowerCase()),
      currency + state.cash,
      state.job === null ? "no job" : "job " + businesses[state.job].role,
      route ? "driving to " + route + ", " + remaining + " m left" : "no trip",
      ...(life.police.unit ? ["police behind the car"] : []),
    ].join(", ");
  }
  // One request to the model. The reply arrives word by word, one JSON object
  // per line, and the last one holds the complete answer.
  async function generate(body, signal, onText) {
    const res = await fetch("/api/nova", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(body),
      signal,
    });
    if (!res.ok) throw Error("Ara " + res.status);
    const reader = res.body.pipeThrough(new TextDecoderStream()).getReader();
    let rest = "",
      last;
    for (;;) {
      const { value, done } = await reader.read();
      if (done) break;
      const lines = (rest + value).split("\n");
      rest = lines.pop();
      for (const item of lines) {
        last = JSON.parse(item);
        if (!last.calls) onText(last.text);
      }
    }
    if (!last?.calls) throw Error("Ara stopped early");
    if (last.rate) $("novaEngine").textContent = engine + " · On device · " + last.rate + " tokens/s";
    return last;
  }
  // Ask the model and show the answer while it is being written. With a `fact`
  // the content is settled and only the words are Ara's.
  async function converse({ text = "", fact, tell = false, next }, aloud, finish) {
    if (fact && !engine) return announce(fact, aloud, next);
    waiting = true;
    const controller = (request = new AbortController()),
      said = tell ? null : line(aloud),
      timeout = setTimeout(() => controller.abort(), 35000),
      now = tell ? snapshot().split(", ").filter((v) => /^\d+:|^(?:sunny|clear|cloudy|rain|storm|fog)/.test(v)).join(", ") + (api.state().speed > 8 && !api.state().onFoot ? ", driving" : "") : snapshot();
    controller.el = said?.el;
    controller.tell = tell;
    document.body.classList.add("novaThinking");
    let out = said;
    const write = (words) => {
      if (request !== controller) return;
      out ??= line(aloud);
      controller.el = out.el;
      out.write(words);
    };
    try {
      const { calls, reply } = await generate({ text, state: now, fact, tell: tell || undefined, turns }, controller.signal, write);
      if (request !== controller) return true;
      turns.push([tell ? phrase.tell(now, fact) : phrase.nova(text, now, fact), reply || "Okay."]);
      if (turns.length > 2) turns.shift();
      waiting = false;
      if (reply) (out ?? line(aloud)).end(reply, next);
      else if (calls.length) out?.el.remove();
      else out.end("Not sure about that one. Name a place, ask for a job or change the weather.");
      finish?.(calls);
      return true;
    } catch {
      if (request !== controller) return true;
      if (fact && !tell) out.end(fact, next);
      else if (tell) out?.el.remove();
      else out.end("That one didn't go through. Try “find a job” or “go to the marina”.");
      if (tell) live.hidden = true;
    } finally {
      clearTimeout(timeout);
      if (request === controller) {
        waiting = false;
        request = null;
        document.body.classList.remove("novaThinking");
      }
    }
  }
  function drop() {
    if (!request) return;
    const { el } = request;
    request.abort();
    request = null;
    waiting = false;
    el?.remove();
    document.body.classList.remove("novaThinking");
  }
  // Nobody is busy, nothing is chasing anyone and no panel is in the way. On a
  // trip she keeps quiet for the last stretch, which has its own updates.
  function free() {
    const { police, heist } = life,
      { paused, route, remaining } = api.state();
    return (
      !waiting && !speaking && !paused && (!route || remaining > 90) && !document.hidden &&
      !police.unit && !police.scene && !police.custody && !heist.hot && !heist.busy && !police.instruction &&
      $("orderDesk").hidden && $("guide").hidden && $("stranger").hidden && !$("blackout").classList.contains("on") &&
      document.activeElement !== field && !globalThis.speechSynthesis?.speaking && !voiceBusy()
    );
  }
  async function speakUp() {
    const s = api.state(),
      pos = api.position(),
      far = (p) => Math.round(Math.hypot(p.x - pos.x, p.z - pos.z));
    const idea = agent.next({
      hour: s.hour,
      sky: s.weather.split("·").at(-1).trim(),
      onFoot: s.onFoot,
      parked: !s.onFoot && !s.speed,
      car: life.garage.current,
      next: models.filter((m) => !life.garage.owns(m.id) && m.price <= state.cash).at(-1),
      driving: !s.onFoot && s.speed > 8,
      trip: s.route,
      zone: zone(pos),
      mph: s.speed,
      clean,
      shop: life.jobs().filter((j) => j.meters > 25 && j.meters < 160).map((j) => ({ ...j, items: businesses[j.style].items }))[0],
      indoors: !!life.shop,
      cash: state.cash,
      tickets: state.tickets,
      job: state.job === null ? null : businesses[state.job],
      jobs: life.jobs(),
      home: far(nearestShop(life.doors, pos, HOME)),
      jeweler: far(nearestShop(life.doors, pos, JEWELER)),
      robbed: state.history.some((h) => h.title === "Robbery"),
      places: Object.fromEntries(Object.entries(places).map(([name, p]) => [name, far(p)])),
    });
    if (!idea) return;
    const { fact, offer: plan } = idea;
    if (plan?.job) lastJob = plan.job;
    const next = plan && {
      label: plan.label,
      run() {
        live.hidden = true;
        offer = null;
        if (plan.job) takeJob(plan.job, true);
        else execute(tools.get(plan.go), true);
      },
    };
    if ((await converse({ fact, tell: true, next }, true)) === undefined && engine) agent.retry(idea);
  }
  // Ara looks through the real job board while the car drives itself.
  function scout(plan) {
    if (state.job !== null) {
      const b = businesses[state.job];
      return plan.destinationShop
        ? tip("The " + b.role + " shift pays " + currency + b.pay + " for three customer requests.")
        : tip("The " + b.role + " shift at " + b.name + " is still open.", { label: "Go to work", run: () => execute(tools.get("go to work"), true) });
    }
    const nearby = life.jobs(plan.goal).filter((j) => j.meters < 450);
    const best = nearby.sort((a, b) => b.pay - a.pay)[0];
    if (!best) return "";
    lastJob = { ...best, near: plan.goal };
    const job = lastJob;
    return tip("The best paid shift near " + plan.name + " is " + best.role + " at " + best.name + ", " + currency + best.pay + ".", {
      label: "Take the shift",
      run: () => takeJob(job, true),
    });
  }
  function tip(fact, next) {
    if (!waiting) converse({ fact, tell: true, next }, true);
    return "";
  }
  const reporter = tripReporter(announce, scout);
  const remarks = {
    Rain: "Rain it is. Easy on the corners, the road is slick.",
    Sunny: "Clear skies. Good day for the waterfront.",
    Cloudy: "Clouds are rolling in.",
    Fog: "Fog's up. Headlights on.",
    Storm: "A thunderstorm is rolling in. Slow down, the roads are soaked.",
    Sunset: "Golden hour. The waterfront looks best right about now.",
    Day: "Daylight again.",
    Night: "Night time. City lights are on.",
  };
  function execute(fn, spoken) {
    const before = api.state();
    fn();
    const after = api.state();
    // A new trip gets its own announcement from the reporter.
    if (after.routeId && before.routeId !== after.routeId) close();
    else if (after.notice !== before.notice && after.notice)
      announce(remarks[after.notice] ?? after.notice, spoken);
  }
  async function searchJobs(text, spoken) {
    const jobs = life.jobs();
    const ranked = /best|high|most|top|paying/.test(text)
      ? jobs.sort((a, b) => b.pay - a.pay)
      : jobs;
    const job =
      ranked.find(
        (j) =>
          text.includes(j.role.toLowerCase()) ||
          text.includes(j.name.toLowerCase()),
      ) ?? ranked[0];
    if (/take me|start |accept |drive me|sign me up|apply |go to /.test(text))
      return takeJob(job, spoken);
    lastJob = job;
    const others = ranked
      .filter((j) => j !== job)
      .slice(0, 2)
      .map((j) => j.role + " " + currency + j.pay + ", " + meters(j.meters));
    const fact = hiring(job);
    const next = { label: "Take the shift", run: () => takeJob(job, spoken) };
    bubble("Also nearby: " + others.join(" / "));
    await converse({ text, fact, next }, spoken);
  }
  function takeJob(job, spoken) {
    if (state.job !== null && state.job !== job.style)
      return announce(
        "Finish the " + businesses[state.job].role + " shift first, or leave it in Jobs.",
        spoken,
      );
    execute(() => {
      close();
      life.accept(job.style, job.near);
    }, spoken);
  }
  // Facts that come straight from the game. Ara words them, but never has to
  // guess a distance or a balance.
  function answer(q) {
    const s = api.state();
    const police = life.police;
    if (/\b(?:flights?|fly|planes?|airfare|boarding|airport tickets?)\b/.test(q)) {
      const cities=Object.values(worlds).filter(w=>w!==world).map(w=>w.city);
      return "From "+world.city+" you can fly to "+cities.join(", ")+". Tickets are "+currency+fare+" at desk 01. Say “take me to the airport”.";
    }
    if (/\b(?:rob|robbery|steal|heist)\b/.test(q))
      return police.robbed || life.heist.hot
        ? "Little late to ask. Lose the police and the bag is yours."
        : "Not recommending it, but every register opens, and Crown Jewelers keeps " + currency + "350 in each display case. The alarm rings immediately. Jewellery alarms normally give you 60 seconds. Nearby patrols recognise repeat offenders.";
    if (/^where do (?:i|we) live|^what(?:'s| is) my address/.test(q))
      return (life.houses?.current ? life.houses.current.address + ", " + life.houses.current.hood : "Bayview Apartments, 12B") + ". Say “take me home” and the car heads there.";
    if (/^(?:what can (?:i|you|we) do|what (?:is|'s) there to do|help me|what should (?:i|we) do|i'm bored)/.test(q)) {
      const best = life.jobs().sort((a, b) => b.pay - a.pay)[0];
      lastJob = best;
      return (
        "The best paid shift is " + best.role + " at " + best.name + ", " + currency + best.pay + ", " + meters(best.meters) +
        " away. Try "+world.sights[0]+" or ask for the airport."
      );
    }
    if (/^(?:how far|how much (?:further|longer)|how long|are we (?:there|close)|where are we (?:going|headed)|route status|eta)/.test(q))
      return s.route
        ? meters(s.remaining) + " left to " + s.route + ", " + duration(s.remaining / (s.onFoot ? 2.5 : 15)) + "."
        : "No trip running. Name a place and the car sets off.";
    if (/(?:what.*balance|how much (?:money|cash)|am i (?:broke|rich)|what.*(?:fines|tickets)|how many tickets)/.test(q))
      return "You have " + money(state.cash) + ", " + state.shifts + " finished shifts and " + state.tickets + " tickets.";
    if (!routeRequest(q) && !speechOrder(q) && /police|cops?\b|chas|pulled over|pull me over|ticket|fined|speed limit/.test(q))
      return police.phase === "chase"
        ? "They're " + police.range + " m back. Stop for three seconds, or stay more than " + police.lead + " m ahead until they lose you."
        : police.unit
          ? "They want you to pull over. Stop and hold still for three seconds."
          : "The limit on this road is " + police.limit + " mph. Four seconds over costs " + currency + "25, or " + currency + "60 from 30 over. " + (police.known ? "A nearby patrol will recognise you immediately." : "A patrol will pull you over.");
    if (/^(?:what.*(?:weather|time)|is it (?:raining|sunny|dark)|how's the weather)/.test(q)) {
      const [time, kind] = s.weather.split("·").map((v) => v.trim());
      return "It's " + time + " and " + ({ Rain: "raining", Fog: "foggy", Storm: "a thunderstorm" }[kind] ?? kind.toLowerCase()) + ".";
    }
    if (/^how fast/.test(q)) return "The car is doing " + s.speed + " mph.";
    if (/^(?:where am i|where are we|what(?: is|'s) (?:near|around|close)|anything (?:near|around))/.test(q)) {
      const pos = api.position();
      const place = Object.entries(places)
        .map(([name, p]) => ({ name, d: Math.hypot(p.x - pos.x, p.z - pos.z) }))
        .sort((a, b) => a.d - b.d)[0];
      const shops = life.jobs().slice(0, 2);
      return (
        "You are " + meters(place.d) + " from " + place.name + ". Closest doors are " +
        shops.map((j) => j.name + ", " + meters(j.meters)).join(" and ") + "."
      );
    }
    if (/what.*(?:my|current) (?:job|shift)|do i have a job/.test(q))
      return state.job === null
        ? "No shift right now. Ask for a job to find one."
        : "You are on a " + businesses[state.job].role + " shift at " + businesses[state.job].name + ".";
  }
  // A word before it costs money: there are a few seconds left to slow down.
  function heed(s, dt) {
    const { police } = life;
    if (s.onFoot || s.paused) return;
    clean = police.overTotal > 3.9 || police.unit ? 0 : clean + s.speed * 0.447 * dt;
    if (police.overTotal > 0.5 && !police.unit && performance.now() > warned) {
      warned = performance.now() + 25000;
      announce("It's " + police.limit + " here and you're doing " + s.speed + ". Ease off.");
    }
  }
  async function submit(raw,spoken=false){
    const text=raw.trim().slice(0,300);
    if(!text)return;
    drop();
    agent.heard();
    if(!spoken)api.mic.cancelAssistant();
    field.value="";field.blur();
    bubble(text,true);
    const normalized=normalizedSpeech(text).replace(/^please /,"").replace(/^(?:can|could|would) (?:you|we) (?:please |just )?/,"").replace(/ please$/,"");
    const current=api.state();
    const burn=roast(text);
    if(burn)return announce(burn,spoken);
    if(/\b(?:don't|do not|never|not|instead of)\b/.test(normalized))return announce("Okay, nothing changed.",spoken);
    const known=answer(normalized);
    if(known)return converse({text,fact:known},spoken);
    if(/^(?:(?:i'll |let's |i want to )?(?:take|accept|do|start|get)(?: me)? (?:that|the|this|it)(?: (?:job|one|shift))?(?: then| now)?|take me there|sign me up|yes(?: do it| please)?|yeah|sure|do it|let's go|let's do it)$/.test(normalized)&&(offer||lastJob)){
      return offer&&!/\b(?:job|shift)\b/.test(normalized)?offer.run():lastJob?takeJob(lastJob,spoken):offer.run();
    }
    const wantsJob=/\b(?:job|jobs|shifts?|employment|hiring|work nearby|make (?:some )?money|earn)\b/.test(normalized)&&!/^open (?:the )?jobs/.test(normalized);
    const travel=routeRequest(normalized);
    const order=speechOrder(normalized);
    const exact=tools.get(shortcut(normalized)??sky(normalized)??normalized);
    if(current.paused && order?.mode!=="Resume" && (travel||order))return announce("The game is paused. Say resume and we're off.",spoken);
    if(wantsJob&&!travel)return searchJobs(normalized,spoken);
    if(order?.mode==="Sequence" || order?.mode==="Then" || order?.mode==="Replace")return execute(()=>run(order),spoken);
    const both=compound(normalized);
    if(travel&&!both){
      execute(travel.tool?tools.get(travel.tool):()=>run(travel.order),spoken);
      return;
    }
    if(!both&&(exact||order))return execute(exact??(()=>run(order)),spoken);
    await converse({text},spoken,(calls)=>{
      if(both)for(const wish of wishes(normalized))execute(tools.get(wish),spoken);
      for(const call of calls)if(!both||call.name!=="set_sky")use(call,spoken);
    });
  }
  // Carry out a tool the model called, with the same code the buttons use.
  const skies={rain:"Rain",sunny:"Sunny",cloudy:"Cloudy",fog:"Fog",storm:"Storm",day:"Day",sunset:"Evening",night:"Night"};
  const switches={stop:"Stop",drive:"Drive","get in":"Enter","get out":"Exit",horn:"Horn","lights on":"Lights","lights off":"Dark","cancel trip":"Cancel"};
  function use({name,args},spoken){
    if(name==="drive_to"){
      const go=tools.get("go to "+args.place.toLowerCase());
      if(go)execute(go,spoken);
    }else if(name==="find_job")searchJobs(args.sort,spoken);
    else if(name==="take_job"){
      const job=life.jobs().find(j=>j.role===args.role);
      if(job)takeJob(job,spoken);
    }else if(name==="set_sky")execute(()=>run({mode:skies[args.sky]}),spoken);
    else if(name==="set_speed"){
      const mph=Math.max(0,Math.min(302,args.mph));
      execute(()=>run(mph?{mode:"Target",mph,down:false}:{mode:"Stop"}),spoken);
    }else if(name==="car")execute(()=>run({mode:switches[args.action]}),spoken);
  }
  $("askForm").onsubmit = (e) => {
    e.preventDefault();
    submit(field.value);
  };
  if (onDuty)
    for (const btn of document.querySelectorAll(".suggestion")) if (/job/.test(btn.textContent)) btn.textContent = "Next target";
  for (const btn of document.querySelectorAll(".suggestion"))
    btn.onclick = () => submit(btn.textContent);
  $("talk").onclick = () => {
    if (speaking) {
      api.mic.finishAssistant();
      return;
    }
    window.speechSynthesis?.cancel();
    speaking = true;
    $("talk").classList.add("active");
    api.mic.assistant(
      (status) => ($("talkLabel").textContent = status),
      (text, error) => {
        speaking = false;
        $("talk").classList.remove("active");
        $("talkLabel").textContent = "Tap to speak";
        if (error) bubble(error);
        if (text) submit(text, true);
      },
    );
  };
  fetch("/api/nova")
    .then((r) => r.json())
    .then((data) => {
      engine = data.available && data.model;
      $("novaEngine").textContent = engine ? engine + " · On device" : "Direct commands only";
    })
    .catch(() => ($("novaEngine").textContent = "Direct commands only"));
  return {
    page,
    // Voice sends everything that is not a driving command here.
    hear(text){
      const t=normalizedSpeech(text);
      const addressed=/\bnova\b/i.test(text);
      const asks=/^(?:what|where|who|why|how|is|are|am|can|could|would|will|do|does|should|tell|find|show|get|give|take|drive|bring|go|let's|let|i want|i wish|i need|i wanna|i'd like|i'm|make|change|set|turn|start|accept|sign|yes|yeah|sure|thanks|thank|any)\b/.test(t);
      if(!addressed&&!asks&&performance.now()>asked&&!routeRequest(t)&&!/\b(?:job|jobs|shift|work|police|cops?)\b/.test(t))return false;
      submit(text,true);
      return true;
    },
    tick(){
      const now=performance.now(),dt=Math.min(.25,(now-ticked)/1000);
      ticked=now;
      const s=api.state();
      reporter.tick({...s,indoors:!!life.shop},!!life.police.unit,dt);
      heed(s,dt);
      if(!s.paused&&agent.tick(dt,free(),state.history,s.onFoot?0:s.speed))speakUp();
      if(!s.paused&&!document.body.classList.contains("choosing"))gossip.update(dt);
      if(anthropic&&!s.paused&&!life.police.unit&&!document.body.classList.contains("choosing")&&(rant-=dt)<0){
        rant=50;
        announce(nextRoast());
      }
    },
    update() {
      const set = (id, text) => {
        if ($(id).textContent !== text) $(id).textContent = text;
      };
      set("lockClock", $("localTime").textContent);
      set(
        "forecast",
        api.state().weather.split("·").at(-1).trim(),
      );
      if (!$("news").hidden) {
        const says = $("news").querySelector(".tvSays");
        const line = life.news.program.says || life.news.program.story?.headline || "";
        if (says && says.textContent !== line) says.textContent = line;
      }
      if (!$("texts").hidden && (thread === STRANGER ? life.escape.typing : gossip.typing) !== lastTyping) renderTexts();
      set("homeCash", money(state.cash));
      set(
        "homeShift",
        criminal
          ? "Wanted by the police"
          : onDuty
          ? "On duty · " + state.duty.arrests + (state.duty.arrests === 1 ? " arrest" : " arrests")
          : state.job === null
          ? "Explore jobs nearby"
          : businesses[state.job].role + " · " + businesses[state.job].name,
      );
    },
  };
}
