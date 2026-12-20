import { currency, world } from "./world.js";
import { forSale, houseById } from "./houses.js";

// The computer on your desk at home: a desktop in the style of the machine you
// bought, with a browser, notes and a clock. The browser opens the city's own
// sites (homes for sale, the news, your bank) and real web pages; sites that
// refuse to be shown inside another page get a button to open them in a tab.
const el = (tag, css = "", text = "") => Object.assign(document.createElement(tag), { className: css, textContent: text });
const NOTES = "racer-notes-v1";

export function openComputer({ device, homes, ledger, news, clock, drive, onClose }) {
  const mac = device.os === "mac";
  document.querySelector(".pcScreen")?.remove();
  const root = el("div", "pcScreen " + (mac ? "mac" : "win"));
  root.setAttribute("role", "dialog");
  root.setAttribute("aria-label", device.name);
  document.body.append(root);
  document.body.classList.add("computing");
  const desktop = el("div", "pcDesktop");
  root.append(desktop);

  // ---- The bars -------------------------------------------------------------
  const time = el("span", "pcClock");
  const tick = () => (time.textContent = clock());
  tick();
  const timer = setInterval(tick, 1000);
  // Bare <header>/<section> tags are styled by the game's HUD, so the
  // computer builds everything from divs.
  const bar = mac ? el("div", "pcMenu") : null,
    appName = el("b", "pcApp", "Finder");
  if (mac) {
    bar.append(el("b", "", "●"), appName, el("span", "", "File"), el("span", "", "Edit"), el("span", "", "View"), el("span", "pcSpacer"), el("span", "", currency + ledger.state.cash), time);
    root.append(bar);
  }
  const dock = el("div", mac ? "pcDock" : "pcTaskbar");
  root.append(dock);
  const icon = (label, glyph, colour, open) => {
    const b = el("button", "pcIcon");
    b.title = label;
    b.setAttribute("aria-label", label);
    const tile = el("span", "", glyph);
    tile.style.background = colour;
    b.append(tile);
    if (!mac) b.append(el("small", "", label));
    b.onclick = open;
    dock.append(b);
    return b;
  };
  if (!mac) {
    const start = el("button", "pcStart", "Start");
    start.onclick = () => menu.classList.toggle("open");
    dock.append(start);
  }
  icon("Browser", "◎", mac ? "linear-gradient(#5ac8fa,#0a84ff)" : "linear-gradient(#36c,#19a3ff)", () => browser());
  icon("Notes", "✎", mac ? "linear-gradient(#ffe27a,#f5b900)" : "linear-gradient(#ffcf4a,#ff9d00)", () => notes());
  icon("Homes", "⌂", "linear-gradient(#ff7b6e,#d6342b)", () => browser("racer://homes"));
  icon("News", "▶", "linear-gradient(#ff5367,#b80f25)", () => browser("racer://news"));
  icon("Bank", "£", "linear-gradient(#53d38b,#16884b)", () => browser("racer://bank"));
  if (!mac) {
    dock.append(el("span", "pcSpacer"));
    dock.append(el("span", "pcTray", currency + ledger.state.cash), time);
  }
  const menu = el("div", "pcStartMenu");
  if (!mac) {
    menu.append(el("b", "", device.name));
    for (const [label, go] of [["Browser", () => browser()], ["Notes", () => notes()], ["Kingston Homes", () => browser("racer://homes")], ["Shut down", shutDown]]) {
      const b = el("button", "", label);
      b.onclick = () => {
        menu.classList.remove("open");
        go();
      };
      menu.append(b);
    }
    root.append(menu);
  }
  const off = el("button", "pcPower", mac ? "Shut Down" : "⏻");
  off.title = "Shut down (Esc)";
  off.onclick = shutDown;
  (mac ? bar : dock).append(off);

  // ---- Windows --------------------------------------------------------------
  let open = null;
  function windowed(title, body) {
    open?.remove();
    const w = el("div", "pcWindow");
    const head = el("div", "pcTitle");
    appName.textContent = title;
    const close = el("button", "pcClose", mac ? "" : "✕");
    close.setAttribute("aria-label", "Close window");
    close.onclick = () => {
      w.remove();
      open = null;
      appName.textContent = "Finder";
    };
    if (mac) head.append(close, el("i", "pcDot y"), el("i", "pcDot g"), el("b", "", title));
    else head.append(el("b", "", title), el("span", "pcSpacer"), close);
    w.append(head, body);
    desktop.append(w);
    open = w;
    return w;
  }

  function notes() {
    const body = el("div", "pcNotes"),
      area = el("textarea", "");
    area.value = localStorage.getItem(NOTES) ?? "Things to do\n· Earn enough for a bigger house\n· Try the Kingston Eye at night\n";
    area.oninput = () => localStorage.setItem(NOTES, area.value);
    body.append(area);
    windowed("Notes", body);
    area.focus();
  }

  // ---- The browser ----------------------------------------------------------
  function browser(first = "racer://start") {
    const body = el("div", "pcBrowser"),
      bar = el("form", "pcAddress"),
      back = el("button", "", "‹"),
      fwd = el("button", "", "›"),
      reload = el("button", "", "↻"),
      field = el("input", ""),
      page = el("div", "pcPage");
    back.type = fwd.type = reload.type = "button";
    field.spellcheck = false;
    field.setAttribute("aria-label", "Address");
    bar.append(back, fwd, reload, field);
    body.append(bar, page);
    windowed("Browser", body);
    const history = [];
    let at = -1;
    function go(input, push = true) {
      const url = address(input);
      if (push) {
        history.splice(at + 1);
        history.push(url);
        at = history.length - 1;
      }
      field.value = url;
      back.disabled = at <= 0;
      fwd.disabled = at >= history.length - 1;
      page.replaceChildren();
      page.scrollTop = 0;
      if (url.startsWith("racer://")) return local(url, page, go);
      web(url, page);
    }
    back.onclick = () => at > 0 && go(history[--at], false);
    fwd.onclick = () => at < history.length - 1 && go(history[++at], false);
    reload.onclick = () => go(history[at], false);
    bar.onsubmit = (e) => {
      e.preventDefault();
      go(field.value);
      field.blur();
    };
    go(first);
  }
  // Something typed in the bar: one of ours, a web address, or a search.
  function address(text) {
    const t = text.trim();
    if (!t) return "racer://start";
    if (/^racer:\/\//i.test(t)) return t.toLowerCase();
    if (/^https?:\/\//i.test(t)) return t;
    if (/^[\w-]+(\.[\w-]+)+(\/\S*)?$/.test(t)) return "https://" + t;
    return "racer://search?q=" + encodeURIComponent(t);
  }
  function web(url, page) {
    const note = el("div", "pcFrameNote");
    note.append(el("span", "", "Some sites will not show inside another page. If this stays blank, open it in a real tab."));
    const out = el("a", "", "Open in a new tab ↗");
    out.href = url;
    out.target = "_blank";
    out.rel = "noopener noreferrer";
    note.append(out);
    const frame = el("iframe", "pcFrame");
    frame.src = url;
    frame.title = url;
    frame.referrerPolicy = "no-referrer";
    frame.setAttribute("sandbox", "allow-scripts allow-same-origin allow-forms allow-popups");
    page.append(note, frame);
  }
  // The city's own corner of the internet.
  function local(url, page, go) {
    const [path, query] = url.slice(8).split("?"),
      q = new URLSearchParams(query ?? "").get("q") ?? "";
    const link = (label, to, css = "pcLink") => {
      const a = el("button", css, label);
      a.type = "button";
      a.onclick = () => go(to);
      return a;
    };
    if (path === "start" || path === "") {
      const hero = el("div", "pcHome");
      hero.append(el("h1", "", "Seekr"));
      const form = el("form", "pcSearch"),
        input = el("input", "");
      input.placeholder = "Search the web or type an address";
      form.append(input, el("button", "", "Search"));
      form.onsubmit = (e) => {
        e.preventDefault();
        go(input.value);
      };
      hero.append(form);
      const tiles = el("div", "pcTiles");
      for (const [label, to, colour] of [
        ["Kingston Homes", "racer://homes", "#d6342b"],
        ["RLN News", "racer://news", "#b80f25"],
        ["City Bank", "racer://bank", "#16884b"],
        ["Wikipedia", "https://en.m.wikipedia.org/wiki/Kingston_upon_Thames", "#3b3f45"],
        ["OpenStreetMap", "https://www.openstreetmap.org/export/embed.html?bbox=-0.33%2C51.39%2C-0.27%2C51.43&layer=mapnik", "#4a7d3a"],
        ["Example", "https://example.com", "#2c5aa0"],
      ]) {
        const b = link(label, to, "pcTile");
        b.style.setProperty("--tile", colour);
        tiles.append(b);
      }
      hero.append(tiles);
      page.append(hero);
      setTimeout(() => input.focus(), 30);
      return;
    }
    if (path === "search") {
      const list = el("div", "pcResults");
      list.append(el("h2", "", "Results for “" + q + "”"));
      const low = q.toLowerCase();
      const ours = [
        [/house|home|property|buy|rent|elmwood|coombe/, "Kingston Homes · Houses for sale", "racer://homes"],
        [/news|rln|story|chase|police/, "RLN News · What happened today", "racer://news"],
        [/bank|money|wallet|balance|cash/, "City Bank · Your account", "racer://bank"],
      ].filter(([re]) => re.test(low));
      for (const [, label, to] of ours) list.append(link(label, to, "pcResult"));
      list.append(link("Wikipedia · " + q, "https://en.m.wikipedia.org/w/index.php?search=" + encodeURIComponent(q), "pcResult"));
      list.append(link("Search the web for “" + q + "” in a real tab", "racer://out?q=" + encodeURIComponent(q), "pcResult"));
      page.append(list);
      return;
    }
    if (path === "out") {
      window.open("https://duckduckgo.com/?q=" + encodeURIComponent(q), "_blank", "noopener,noreferrer");
      page.append(el("p", "pcEmpty", "Opened in a new tab."));
      return;
    }
    if (path === "homes") {
      const list = el("div", "pcResults homes");
      list.append(el("h2", "", "Kingston Homes"));
      const now = homes.current;
      list.append(el("p", "", "You live at " + (now ? now.address + ", " + now.hood : "nowhere yet") + ". Balance " + currency + ledger.state.cash + "."));
      for (const h of [...ledger.state.houses.map(houseById).filter(Boolean), ...forSale()]) {
        const mine = homes.owns(h.id),
          row = el("div", "pcHouse");
        const text = el("div", "");
        text.append(el("b", "", h.address), el("span", "", h.hood + " · " + h.bedrooms + " bedrooms" + (h.big ? " · detached, big garden" : " · garden and garage")));
        const act = el("button", "", mine ? (h.id === ledger.state.home ? "You live here" : "Move in") : currency + h.price.toLocaleString("en"));
        act.disabled = mine ? h.id === ledger.state.home : ledger.state.cash < h.price;
        act.onclick = () => {
          if (mine ? homes.live(h.id) : homes.buy(h.id)) {
            row.classList.add("bought");
            act.textContent = mine ? "Moved in" : "Bought";
            act.disabled = true;
            const there = el("button", "pcGo", "Drive there now");
            there.onclick = () => {
              shutDown();
              drive();
            };
            row.append(there);
          }
        };
        row.append(text, act);
        list.append(row);
      }
      page.append(list);
      return;
    }
    if (path === "news") {
      const list = el("div", "pcResults");
      list.append(el("h2", "", "RLN News"));
      const stories = news?.rundown ?? [];
      if (!stories.length) list.append(el("p", "pcEmpty", "Quiet day in " + world.city + "."));
      for (const s of stories) {
        const row = el("article", "pcStory");
        row.append(el("small", "", s.kicker + (s.clock ? " · " + s.clock : "")), el("b", "", s.headline), el("p", "", s.text));
        list.append(row);
      }
      page.append(list);
      return;
    }
    if (path === "bank") {
      const list = el("div", "pcResults");
      list.append(el("h2", "", "City Bank"));
      const card = el("div", "pcBank");
      card.append(el("span", "", world.city + " · Current account"), el("b", "", currency + ledger.state.cash));
      list.append(card);
      for (const item of ledger.state.history) {
        const row = el("div", "pcReceipt", item.title);
        row.append(el("b", "", (item.amount < 0 ? "−" : "+") + currency + Math.abs(item.amount)));
        list.append(row);
      }
      page.append(list);
      return;
    }
    page.append(el("p", "pcEmpty", "That page does not exist."));
  }

  function shutDown() {
    clearInterval(timer);
    removeEventListener("keydown", escape, true);
    root.remove();
    document.body.classList.remove("computing");
    onClose?.();
  }
  function escape(e) {
    if (e.code === "Escape") {
      e.preventDefault();
      shutDown();
    }
    e.stopPropagation();
  }
  addEventListener("keydown", escape, true);
  // A moment of start-up, then the browser.
  root.classList.add("booting");
  setTimeout(() => {
    root.classList.remove("booting");
    browser();
  }, 900);
  return { close: shutDown };
}
