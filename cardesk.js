import { currency } from "./world.js";

// What a car can do, as four bars out of the best there is.
const bars = [
  ["Speed", (m) => m.top / 302],
  ["Power", (m) => m.go / 1.6],
  ["Grip", (m) => m.grip / 1.45],
  ["Armour", (m) => 0.36 / m.soft],
];
// One car, for the showroom and for the phone: what it is, its colours and
// the buttons that buy it or bring it round.
export function carCard(model, garage, { cash, here = false, full = true, buy, take, color, visit }) {
  const make = (tag, css, text = "") => Object.assign(document.createElement(tag), { className: css, textContent: text });
  const root = make("div", "carCard"),
    mine = garage.owns(model.id),
    current = garage.current === model;
  const head = make("div", "carHead"),
    names = make("div", "");
  names.append(make("b", "", model.name), make("span", "", model.kind));
  head.append(names, make("strong", mine ? "mine" : "", current ? "Driving" : mine ? "Yours" : currency + model.price));
  root.append(head);
  if (full) root.append(make("p", "", model.about));
  const stats = make("div", "carStats");
  for (const [name, value] of bars) {
    const bar = make("i", "");
    bar.style.setProperty("--full", Math.round(100 * Math.min(1, value(model))) + "%");
    const row = make("div", "");
    row.append(make("span", "", name), bar);
    stats.append(row);
  }
  root.append(stats);
  if (mine || here) {
    const swatches = make("div", "carColors"),
      now = garage.paint(model.id);
    model.colors.forEach((c, i) => {
      const b = make("button", c === now ? "on" : "");
      b.style.background = "#" + c[1].toString(16).padStart(6, "0");
      b.title = c[0];
      b.setAttribute("aria-label", c[0]);
      b.onclick = () => color(model.id, i);
      swatches.append(b);
    });
    root.append(swatches);
  }
  const button = make("button", "carGo");
  if (mine) {
    button.textContent = current ? (here ? "Drive it away" : "You are driving it") : "Drive this one";
    button.disabled = current && !here;
    button.onclick = () => take(model.id);
  } else if (here) {
    const short = model.price - cash;
    button.textContent = short > 0 ? currency + short + " short · Earn it in Jobs" : "Buy it · " + currency + model.price;
    button.disabled = short > 0;
    button.onclick = () => buy(model.id);
  } else {
    button.textContent = "See it at Legends Motors";
    button.onclick = visit;
  }
  root.append(button);
  return root;
}
