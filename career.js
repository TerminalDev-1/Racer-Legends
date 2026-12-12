export const businesses = [
  {
    name: "Pacific Coffee",
    role: "Barista",
    pay: 65,
    color: 0x155952,
    items: ["Latte", "Espresso", "Mocha"],
  },
  {
    name: "North Bank",
    role: "Teller",
    pay: 90,
    color: 0x203664,
    items: ["Deposit", "Transfer", "Withdrawal"],
  },
  {
    name: "Cedar Hotel",
    role: "Concierge",
    pay: 80,
    color: 0x79412c,
    items: ["Key card", "Wake-up call", "Taxi"],
  },
  {
    name: "Fresh Market",
    role: "Grocer",
    pay: 55,
    color: 0x9e3826,
    items: ["Apples", "Bread", "Milk"],
  },
  {
    name: "Atlas",
    role: "Stylist",
    pay: 70,
    color: 0x433d55,
    items: ["Jacket", "Jeans", "Scarf"],
  },
  {
    name: "Bay Pharmacy",
    role: "Cashier",
    pay: 60,
    color: 0x157069,
    items: ["Soap", "Toothbrush", "Sunscreen"],
  },
  {
    name: "Port Goods",
    role: "Dispatcher",
    pay: 85,
    color: 0x224373,
    items: ["Express", "Standard", "Overnight"],
  },
  {
    name: "Kino",
    role: "Usher",
    pay: 60,
    color: 0x963248,
    items: ["Screen 1", "Screen 2", "Screen 3"],
  },
];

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

// Repeat employers throughout the street grid, including negative coordinates.
export function shopStyle(avenue, z, side) {
  if (avenue === 120 && z === 60) return side === 1 ? 0 : 2;
  const row =
    Math.floor(z / 120) * 3 + Math.round(((((z % 120) + 120) % 120) - 30) / 30);
  return (
    (((row * 3 + Math.round(avenue / 120) * 5 + (side === 1 ? 4 : 0)) % 8) +
      8) %
    8
  );
}
