import { chains } from "./chains.js";
import { region } from "./world.js";

export const businesses = [
  {
    name: "Station Coffee",
    role: "Barista",
    pay: 65,
    till: 110,
    color: 0x155952,
    items: ["Latte", "Espresso", "Mocha"],
  },
  {
    name: "North Bank",
    role: "Teller",
    pay: 90,
    till: 640,
    color: 0x203664,
    items: ["Deposit", "Transfer", "Withdrawal"],
  },
  {
    name: "Cedar Hotel",
    role: "Concierge",
    pay: 80,
    till: 220,
    color: 0x79412c,
    items: ["Key card", "Wake-up call", "Taxi"],
  },
  {
    name: "Fresh Market",
    role: "Grocer",
    pay: 55,
    till: 170,
    color: 0x9e3826,
    items: ["Apples", "Bread", "Milk"],
  },
  {
    name: "Atlas",
    role: "Stylist",
    pay: 70,
    till: 190,
    color: 0x433d55,
    items: ["Jacket", "Jeans", "Scarf"],
  },
  {
    name: "Bay Pharmacy",
    role: "Cashier",
    pay: 60,
    till: 180,
    color: 0x157069,
    items: ["Soap", "Toothbrush", "Sunscreen"],
  },
  {
    name: "Port Goods",
    role: "Dispatcher",
    pay: 85,
    till: 260,
    color: 0x224373,
    items: ["Express", "Standard", "Overnight"],
  },
  {
    name: "Kino",
    role: "Usher",
    pay: 60,
    till: 150,
    color: 0x963248,
    items: ["Screen 1", "Screen 2", "Screen 3"],
  },
  {
    name: "Crown Jewelers",
    role: "Jeweler",
    pay: 100,
    till: 0, // the money is in the display cases
    color: 0x1d2b4a,
    items: ["Ring", "Watch", "Necklace"],
  },
  ...(region === "uk" ? chains : []),
  // There is one in every city, and it goes last so nobody's job changes.
  {
    role: "Bartender", pay: 75, till: 420,
    ...{
      uk: { name: "The Swan & Anchor", sign: "The Swan & Anchor", color: 0x16372b, items: ["Pint of bitter", "Gin and tonic", "Pork scratchings"] },
      pk: { name: "Anarkali Lounge", sign: "Anarkali Lounge", color: 0x5a1f3a, items: ["Mint margarita", "Doodh patti", "Seekh kebab"] },
      in: { name: "Harbour Bar", sign: "Harbour Bar", color: 0x123f52, items: ["Rum and cola", "Lime soda", "Masala peanuts"] },
      us: { name: "McGinty's Bar", sign: "McGinty's", color: 0x1c3526, items: ["Draft beer", "Whiskey sour", "Hot wings"] },
    }[region],
    ink: "#e9c877", font: "700 92px Georgia", shelves: ["bottles"], islands: "cafe",
    also: /\b(?:the |a )?(?:bar|pub|tavern|lounge)\b/,
  },
];
export const JEWELER = 8,
  BAR = businesses.length - 1,
  HOME = 100;
export const isChain = (style) => style > JEWELER && style < HOME;
// Home has a door like the shops do, but nobody works there. In Kingston it is
// whichever house you live in (houses.js); elsewhere a rented apartment.
export const home = { name: region === "uk" ? "Home" : "Bayview Apartments", short: "home" };
// Places with a whole block to themselves. (x, z) is the middle of the block
// and `side` the way the front door faces, like a shop's.
export const DEALER = 101,
  COURT = 102,
  NEWS = 103,
  APPLE = 104,
  MICROSOFT = 105,
  FLATS = 110,
  // Rooms without a sign on the door.
  HIDEOUT = 111,
  HANGAR = 112;
// Blocks of flats around the city. Residents only, unless you can open a lock.
export const flats = { uk: "Canbury Court", pk: "Gulberg Apartments", in: "Sea View Apartments", us: "Hudson Apartments" }[region];
export const venues = [
  { style: DEALER, name: "Legends Motors", x: 180, z: 180, side: -1, also: /\b(?:car )?dealer(?:ship|s)?\b|\bcar (?:showroom|shop|lot)\b|\bshowroom\b|\blegends? motors?\b|\b(?:buy|get) (?:me )?(?:a |another )?(?:new |better |faster )*car\b/ },
  { style: COURT, name: { uk: "Crown Court", us: "Criminal Court" }[region] ?? "Sessions Court", x: 300, z: 180, side: -1, also: /\b(?:(?:crown|criminal|sessions) court|court ?house|courtroom|the court)\b/ },
  { style: NEWS, name: "RLN News", x: 60, z: 300, side: 1, also: /\brln\b|\bnews ?(?:station|room|studio|building|centre|center|desk)\b|\btv (?:station|studio)\b|\bbroadcasting\b/ },
  // Eden Walk, on Kingston's new east side: the two computer shops face each
  // other across Terminal Way.
  ...(region === "uk"
    ? [
        { style: APPLE, name: "Apple Store", x: 780, z: -300, side: 1, also: /\bapple(?: store| shop)?\b|\b(?:buy|get) (?:me )?(?:a )?(?:mac(?:book)?|imac)\b/ },
        { style: MICROSOFT, name: "Microsoft Store", x: 900, z: -300, side: -1, also: /\bmicrosoft(?: store| shop)?\b|\b(?:buy|get) (?:me )?(?:a )?(?:surface|windows pc|gaming pc|pc)\b/ },
      ]
    : []),
];
export const venueAt = (x, z) => venues.find((v) => v.x === x && v.z === z);
export const venue = (style) => (style === HOME ? home : style === FLATS ? { name: flats, style } : style === HIDEOUT ? { name: "Your brother’s place", style } : style === HANGAR ? { name: "Undisclosed location", style } : style > HOME ? venues.find((v) => v.style === style) : businesses[style]);

export function economy(storage) {
  const key = "pacific-career-v1";
  let saved;
  try {
    saved = JSON.parse(storage?.getItem(key));
  } catch {}
  const state = {
    cash: 120,
    shifts: 0,
    tickets: 0,
    job: null,
    history: [],
    jacket: 0,
    ...saved,
  };
  function save() {
    try {
      storage?.setItem(key, JSON.stringify(state));
    } catch {}
  }
  function transact(title, amount) {
    state.cash += amount;
    state.history.unshift({ title, amount });
    state.history.length = Math.min(6, state.history.length);
    save();
  }
  return {
    state,
    save,
    earn: (title, amount) => transact(title, amount),
    pay(title, amount) {
      if (state.cash < amount) return false;
      transact(title, -amount);
      return true;
    },
    accept(style) {
      if (!businesses[style]) return;
      state.job = style;
      save();
    },
    cancel() {
      state.job = null;
      save();
    },
    finish(style) {
      if (state.job !== style) return false;
      state.job = null;
      state.shifts++;
      transact(businesses[style].role, businesses[style].pay);
      return true;
    },
    // An officer took a speeding fine back, so it never happened.
    forgive(title = "Speeding fine") {
      const i = state.history.findIndex((h) => h.title === title);
      if (i < 0) return false;
      state.cash -= state.history[i].amount;
      state.tickets = Math.max(0, state.tickets - 1);
      state.history.splice(i, 1);
      save();
      return true;
    },
    ticket(amount=25,title="Speeding fine") {
      state.tickets++;
      const fine = Math.min(state.cash, amount);
      transact(title, -fine);
      return fine;
    },
  };
}

export function nearestShop(shops, pos, style) {
  let best,
    dist = Infinity;
  for (const shop of shops) {
    if (style !== undefined && shop.style !== style) continue;
    const d = (shop.x - pos.x) ** 2 + (shop.z - pos.z) ** 2;
    if (d < dist) {
      dist = d;
      best = shop;
    }
  }
  return best;
}

// The chains you pass first, up and down the avenue you start on. Side 1 is
// west of the road.
const high = {
  "90,1": "Woolworths", "90,-1": "Wilko", "-30,-1": "Greggs", "-60,1": "Primark", "-90,1": "Greggs", "-90,-1": "Boots",
  "150,1": "Tesco Express", "180,1": "Argos", "210,1": "HMV", "-150,1": "WHSmith", "-180,1": "Bentalls", "-210,1": "Nando's",
  "-180,-1": "Woolworths", "-210,-1": "Wilko",
};
// Repeat employers throughout the street grid, including negative coordinates.
const stalls = businesses.map((_, i) => i).filter((i) => i !== JEWELER && i !== BAR);
export function shopStyle(avenue, z, side) {
  if (avenue === 120 && z === 60) return side === 1 ? 0 : 2;
  // Across from each other on the first block: home and the jeweler. Kingston's
  // old Bayview Apartments are gone; people there live in houses now.
  if (avenue === 120 && z === 30) return side === 1 ? (region === "uk" ? businesses.findIndex((b) => b.name === "Tesco Express") : HOME) : JEWELER;
  // A bar down the avenue, and flats on the streets on both sides of it.
  if (avenue === 120 && z === -150 && side === -1) return BAR;
  if (z === 30 && ((avenue === 240 && side === 1) || (avenue === 0 && side === -1))) return FLATS;
  const chain = avenue === 120 && high[z + "," + side];
  if (chain && region === "uk") return businesses.findIndex((b) => b.name === chain);
  const row =
    Math.floor(z / 120) * 3 + Math.round(((((z % 120) + 120) % 120) - 30) / 30);
  // A few more jewelers, spread over the city.
  if ((((row * 5 + (avenue / 120) * 3 + (side === 1 ? 2 : 0)) % 19) + 19) % 19 === 4) return JEWELER;
  const kind = (((row * 7 + (avenue / 120) * 5 + (side === 1 ? 3 : 0)) % 17) + 17) % 17;
  if (kind === 6 || kind === 13) return FLATS;
  if (kind === 9) return BAR;
  const n = stalls.length;
  return stalls[(((row * 3 + Math.round(avenue / 120) * 5 + (side === 1 ? 4 : 0)) % n) + n) % n];
}
