// The British high street. Names are set in plain type and the colours are
// approximations; nothing here copies a logo. See THIRD_PARTY_NOTICES.md.
//  ink, band and type dress the shopfront; shelves and islands name what
//  stock.js puts inside; `also` is how people say the name out loud.
export const chains = [
  {
    name: "Woolworths", role: "Shop assistant", pay: 70, till: 230, color: 0xc4161c,
    items: ["Pick 'n' mix", "School uniform", "Toy car"],
    ink: "#ffffff", font: "900 92px Arial", sign: "WOOLWORTHS",
    shelves: ["sweets", "toys", "boxes", "toys"], islands: "sweets", also: /\bwool(?:worths|worth|ies)\b/,
  },
  {
    name: "Wilko", role: "Shelf stacker", pay: 66, till: 200, color: 0xd5202b,
    items: ["Paint tin", "Garden seeds", "Storage box"],
    ink: "#ffffff", font: "900 104px Arial", sign: "wilko",
    shelves: ["tins", "boxes", "bottles", "tins"], islands: "tubs", also: /\bwil[ck]o(?:'?s)?\b/,
  },
  {
    name: "Currys PC World", role: "Tech adviser", pay: 95, till: 480, color: 0x4b1a87,
    items: ["4K TV", "Gaming laptop", "Washing machine"],
    ink: "#ffffff", font: "900 84px Arial", sign: "Currys  PC World",
    shelves: ["screens"], islands: "laptops", also: /\bcurr(?:y'?s|ies)\b|\bpc world\b/,
  },
  {
    name: "Greggs", role: "Baker", pay: 62, till: 160, color: 0x00539f,
    items: ["Sausage roll", "Steak bake", "Yum yum"],
    ink: "#ffffff", font: "900 98px Arial", sign: "GREGGS",
    shelves: ["pastry", "pastry", "bottles", "boxes"], islands: "cafe", also: /\bgr[ei]gg'?s\b/,
  },
  {
    name: "Boots", role: "Pharmacist", pay: 88, till: 260, color: 0x05054b,
    items: ["Prescription", "Shampoo", "Meal deal"],
    ink: "#ffffff", font: "italic 700 102px Georgia", sign: "Boots",
    shelves: ["bottles", "tubes", "bottles", "boxes"], islands: "tubs", also: /\bboots\b/,
  },
  {
    name: "Tesco Express", role: "Checkout operator", pay: 64, till: 210, color: 0x00539f, band: "#f4f6f8",
    items: ["Meal deal", "Pint of milk", "Crisps"],
    ink: "#d5121e", font: "900 90px Arial", sign: "TESCO  express",
    shelves: ["fruit", "tins", "bottles", "boxes"], islands: "fruit", also: /\btesco(?:'?s)?\b/,
  },
  {
    name: "Primark", role: "Sales assistant", pay: 68, till: 250, color: 0x0a8fc4,
    items: ["Hoodie", "Pyjamas", "Trainers"],
    ink: "#ffffff", font: "700 94px Arial", sign: "PRIMARK",
    shelves: ["folded", "folded", "shoes", "folded"], islands: "rails", also: /\bprimark(?:'?s)?\b/,
  },
  {
    name: "Argos", role: "Collection assistant", pay: 72, till: 220, color: 0xd42114,
    items: ["Order 214", "Order 215", "Order 216"],
    ink: "#ffffff", font: "900 104px Arial", sign: "Argos",
    shelves: ["parcels"], islands: "catalogues", also: /\bargos\b/,
  },
  {
    name: "WHSmith", role: "Bookseller", pay: 63, till: 170, color: 0x003b86,
    items: ["Newspaper", "Notebook", "Biro"],
    ink: "#ffffff", font: "700 94px Georgia", sign: "WHSmith",
    shelves: ["books"], islands: "catalogues", also: /\bw ?h ?smith'?s?\b/,
  },
  {
    name: "HMV", role: "Record clerk", pay: 67, till: 180, color: 0xd6006d,
    items: ["Vinyl", "Poster", "Headphones"],
    ink: "#ffffff", font: "italic 900 108px Arial", sign: "hmv",
    shelves: ["records"], islands: "records", also: /\bh ?m ?v\b/,
  },
  {
    name: "Bentalls", role: "Personal shopper", pay: 92, till: 420, color: 0x1d3b31,
    items: ["Handbag", "Perfume", "Winter coat"],
    ink: "#ecd3a0", font: "600 92px Georgia", sign: "BENTALLS",
    shelves: ["bags", "tubes", "shoes", "folded"], islands: "rails", also: /\bbentall'?s?\b/,
  },
  {
    name: "Nando's", role: "Griller", pay: 74, till: 190, color: 0x1a1714,
    items: ["Half chicken", "Peri chips", "Halloumi"],
    ink: "#e6402a", font: "900 98px Georgia", sign: "Nando's",
    shelves: ["bottles", "bottles", "tins", "bottles"], islands: "cafe", also: /\bnando'?s?\b/,
  },
];
