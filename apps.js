import {tripReporter,routeRequest,meters,duration} from "./copilot.js";
import {speechOrder,normalizedSpeech} from "./speech.js";
import { shortcut, sky, compound, wishes } from "./intent.js";
import { HOME, businesses } from "./career.js";
import { places } from "./navigation.js";
import { command } from "./commands.js";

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
      home: "Pacific",
      nova: "Nova",
      maps: "Maps",
      jobs: "Jobs",
      wallet: "Wallet",
    }[name];
    $("goHome").style.visibility = name === "home" ? "hidden" : "visible";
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
        add(btn, "b", "$" + pay);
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
    if (name === "wallet") {
      const list = $("wallet");
      list.replaceChildren();
      const card = add(list, "div", "", "walletCard");
      add(card, "span", "Pacific · City account");
      add(card, "b", "$" + state.cash);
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
          (item.amount < 0 ? "−" : "+") + "$" + Math.abs(item.amount),
        );
      }
    }
    if (name === "nova") messages.scrollTop = messages.scrollHeight;
  }
  for (const el of document.querySelectorAll("[data-page]"))
    el.onclick = () => page(el.dataset.page);
  $("goHome").onclick = $("homeLine").onclick = () => page("home");
  for (const app of ["maps", "wallet", "jobs"])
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
  let hideTimer, lastJob, request, ticked = 0;
  function announce(text, aloud = true) {
    bubble(text);
    while (messages.children.length > 60) messages.firstElementChild.remove();
    $("novaLiveText").textContent = text;
    live.hidden = false;
    live.classList.remove("in");
    void live.offsetWidth;
    live.classList.add("in");
    clearTimeout(hideTimer);
    hideTimer = setTimeout(() => (live.hidden = true), 3200 + text.length * 48);
    if (aloud) api.speak(text, "nova");
  }
  // Look through the real job board while the car drives itself.
  function scout(plan) {
    if (state.job !== null) {
      const b = businesses[state.job];
      return plan.destinationShop
        ? "The " + b.role + " shift pays $" + b.pay + " for three customer requests."
        : "Your " + b.role + " shift is still open. Say “go to work” when you're ready.";
    }
    const nearby = life.jobs(plan.goal).filter((j) => j.meters < 450);
    const best = nearby.sort((a, b) => b.pay - a.pay)[0];
    if (!best) return "";
    lastJob = { ...best, near: plan.goal };
    return (
      "Checked the job board on the way. Best pay near there is " + best.role + " at " + best.name +
      ", $" + best.pay + ". Say “take that job” to go straight to it."
    );
  }
  const reporter = tripReporter(announce, scout);
  const remarks = {
    Rain: "Rain it is. Easy on the corners, the road is slick.",
    Sunny: "Clear skies. Good day for the coast road.",
    Cloudy: "Clouds are rolling in.",
    Fog: "Fog's up. Headlights on.",
    Sunset: "Golden hour. Ocean Drive looks best right about now.",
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
  function searchJobs(text, spoken) {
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
      .map((j) => j.role + " $" + j.pay + ", " + meters(j.meters));
    announce(
      job.role + " at " + job.name + " pays $" + job.pay + " and is " + meters(job.meters) +
        " away. Say “take that job” and the car will drive you there.",
      spoken,
    );
    bubble("Also nearby: " + others.join(" / "));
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
  // Answers that come straight from the game, never from the language model.
  function answer(q) {
    const s = api.state();
    const police = life.police;
    if (/^(?:hi|hello|hey|yo|what's up|sup|you there|are you there|nova)$/.test(q))
      return s.route
        ? "Right here. " + meters(s.remaining) + " to " + s.route + "."
        : "Hey! Where to? Name a place, or ask for a job.";
    if (/^(?:thanks|thank you|nice|cool|good job|great|awesome)\b/.test(q)) return "Anytime!";
    if (/\b(?:rob|robbery|steal|heist)\b/.test(q))
      return police.robbed || life.heist.hot
        ? "Little late to ask. Lose the police and the bag is yours."
        : "Not recommending it, but every register opens, and Crown Jewelers keeps $350 in each display case. The alarm goes off every single time.";
    if (/^where do (?:i|we) live|^what(?:'s| is) my address/.test(q))
      return "Bayview Apartments, 12B. Say “take me home” and the car heads there.";
    if (/who are you|what are you|your name/.test(q))
      return "Nova, your co-pilot. Driving, jobs, weather and directions are all a sentence away.";
    if (/^(?:what can (?:i|you|we) do|what (?:is|'s) there to do|help me|what should (?:i|we) do|i'm bored)/.test(q)) {
      const best = life.jobs().sort((a, b) => b.pay - a.pay)[0];
      lastJob = best;
      return (
        "Best money right now is " + best.role + " at " + best.name + ", $" + best.pay + ", " + meters(best.meters) +
        " away. Or take a ride to the Marina or Old Town. Say the word and the car sets off."
      );
    }
    if (/^(?:how far|how much (?:further|longer)|how long|are we (?:there|close)|where are we (?:going|headed)|route status|eta)/.test(q))
      return s.route
        ? meters(s.remaining) + " left to " + s.route + ", " + duration(s.remaining / (s.onFoot ? 2.5 : 15)) + "."
        : "No trip running. Name a place and the car sets off.";
    if (/(?:what.*balance|how much (?:money|cash)|am i (?:broke|rich)|what.*(?:fines|tickets)|how many tickets)/.test(q))
      return "You have $" + state.cash + ", " + state.shifts + " finished shifts and " + state.tickets + " tickets.";
    if (/police|cops?\b|chas|pulled over|pull me over|ticket|fined|speed limit/.test(q))
      return police.phase === "chase"
        ? "They're " + police.range + " m back. Stop for three seconds, or stay more than 170 m ahead until they lose you."
        : police.unit
          ? "They want you to pull over. Stop and hold still for three seconds."
          : "The limit is 55 mph. Going over costs $25, or $60 above 85, and gets you pulled over.";
    if (/^(?:what.*(?:weather|time)|is it (?:raining|sunny|dark)|how's the weather)/.test(q)) {
      const [time, kind] = s.weather.split("·").map((v) => v.trim());
      return "It's " + time + " and " + ({ Rain: "raining", Fog: "foggy" }[kind] ?? kind.toLowerCase()) + ".";
    }
    if (/^how fast/.test(q)) return "You're doing " + s.speed + " mph.";
    if (/^(?:where am i|where are we|what(?: is|'s) (?:near|around|close)|anything (?:near|around))/.test(q)) {
      const pos = api.position();
      const place = Object.entries(places)
        .map(([name, p]) => ({ name, d: Math.hypot(p.x - pos.x, p.z - pos.z) }))
        .sort((a, b) => a.d - b.d)[0];
      const shops = life.jobs().slice(0, 2);
      return (
        "You're " + meters(place.d) + " from " + place.name + ". Closest doors are " +
        shops.map((j) => j.name + ", " + meters(j.meters)).join(" and ") + "."
      );
    }
    if (/what.*(?:my|current) (?:job|shift)|do i have a job/.test(q))
      return state.job === null
        ? "No shift right now. Ask for a job to find one."
        : "You're on a " + businesses[state.job].role + " shift at " + businesses[state.job].name + ".";
  }
  async function submit(raw,spoken=false){
    const text=raw.trim().slice(0,300);
    if(!text)return;
    if(waiting){request.abort();request=null;waiting=false;messages.lastElementChild?.remove()}
    if(!spoken)api.mic.cancelAssistant();
    field.value="";field.blur();
    bubble(text,true);
    const normalized=normalizedSpeech(text).replace(/^please /,"").replace(/^(?:can|could|would) (?:you|we) (?:please |just )?/,"").replace(/ please$/,"");
    const current=api.state();
    if(/\b(?:don't|do not|never|not|instead of)\b/.test(normalized))return announce("Okay, nothing changed.",spoken);
    const known=answer(normalized);
    if(known)return announce(known,spoken);
    if(/^(?:(?:i'll |let's |i want to )?(?:take|accept|do|start|get)(?: me)? (?:that|the|this|it)(?: (?:job|one|shift))?(?: then| now)?|take me there|sign me up|yes(?: do it| please)?|yeah|sure|do it|let's go|let's do it)$/.test(normalized)&&lastJob){
      return takeJob(lastJob,spoken);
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
    const {weather, onFoot, speed, route, paused} = current;
    const hour = weather.split("·").map((v) => v.trim().toLowerCase());
    const snapshot = [
      life.shop ? "inside " + (businesses[life.shop.style]?.name ?? "home") : onFoot ? "on foot" : "in the car",
      ...(onFoot ? [] : [speed ? speed + " mph" : "parked"]),
      ...hour,
      "$" + state.cash,
      state.job === null ? "no job" : "job " + businesses[state.job].role,
      route ? "driving to " + route + ", " + current.remaining + " m left" : "no trip",
      ...(life.police.unit ? ["police behind the car"] : []),
    ].join(", ");
    waiting=true;
    const pending=bubble("Checking the city…");
    const controller=request=new AbortController();
    const timeout=setTimeout(()=>controller.abort(),35000);
    try{
      const res=await fetch("/api/nova",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify({text,state:snapshot}),signal:controller.signal});
      if(!res.ok)throw Error();
      const {calls=[],reply=""}=await res.json();
      if(request!==controller)return;
      pending.remove();
      if(both)for(const wish of wishes(normalized))execute(tools.get(wish),spoken);
      for(const call of calls)if(!both||call.name!=="set_sky")use(call,spoken);
      if(!calls.length)announce(reply||"Not sure about that one. Name a place, ask for a job or change the weather.",spoken);
    }catch{
      if(request===controller)pending.textContent="That one didn't go through. Try “find a job” or “go to the marina”.";
    }finally{
      clearTimeout(timeout);
      if(request===controller){waiting=false;request=null}
    }
  }
  // Carry out a tool the model called, with the same code the buttons use.
  const skies={rain:"Rain",sunny:"Sunny",cloudy:"Cloudy",fog:"Fog",day:"Day",sunset:"Evening",night:"Night"};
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
      $("novaEngine").textContent = data.available
        ? data.model + " · On device"
        : "Direct commands only";
    })
    .catch(() => ($("novaEngine").textContent = "Direct commands only"));
  return {
    page,
    // Voice sends everything that is not a driving command here.
    hear(text){
      const t=normalizedSpeech(text);
      const addressed=/\bnova\b/i.test(text);
      const asks=/^(?:what|where|who|why|how|is|are|am|can|could|would|will|do|does|should|tell|find|show|get|give|take|drive|bring|go|let's|let|i want|i wish|i need|i wanna|i'd like|i'm|make|change|set|turn|start|accept|sign|yes|yeah|sure|thanks|thank|any)\b/.test(t);
      if(!addressed&&!asks&&!routeRequest(t)&&!/\b(?:job|jobs|shift|work|police|cops?)\b/.test(t))return false;
      submit(text,true);
      return true;
    },
    tick(){
      const now=performance.now(),dt=Math.min(.25,(now-ticked)/1000);
      ticked=now;
      reporter.tick({...api.state(),indoors:!!life.shop},!!life.police.unit,dt);
    },
    cancel(){if(request){request.abort();request=null;waiting=false;messages.lastElementChild?.remove()}},
    update() {
      const set = (id, text) => {
        if ($(id).textContent !== text) $(id).textContent = text;
      };
      set("lockClock", $("localTime").textContent);
      set(
        "forecast",
        "Pacific Coast · " + api.state().weather.split("·").at(-1).trim(),
      );
      set("homeCash", "$" + state.cash);
      set(
        "homeShift",
        state.job === null
          ? "Explore jobs nearby"
          : businesses[state.job].role + " · " + businesses[state.job].name,
      );
    },
  };
}
