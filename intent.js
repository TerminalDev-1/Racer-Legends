import { businesses } from "./career.js";

// Everyday names for the employers.
const trades = [
  ["movie theater", "Usher"],
  ["cinema", "Usher"],
  ["coffee shop", "Barista"],
  ["cafe", "Barista"],
  ["bank", "Teller"],
  ["hotel", "Concierge"],
  ["grocery store", "Grocer"],
  ["supermarket", "Grocer"],
  ["clothes store", "Stylist"],
  ["clothing store", "Stylist"],
  ["pharmacy", "Cashier"],
  ["jewelry store", "Jeweler"],
];
// Keep common requests predictable. Longer, less structured requests go to the model.
export function shortcut(text) {
  const t = text
    .replace(/^(?:please |hey nova |nova )/, "")
    .replace(/ please$/, "");
  if (
    /^(?:find|show|get|open|give)(?: me)? (?:a |the |available )?(?:jobs?|shifts?|work|jobs board)$/.test(
      t,
    )
  )
    return "open jobs";
  if (/^(?:check|show|open)(?: me)? (?:my )?(?:balance|wallet|money)$/.test(t))
    return "open wallet";
  if (
    /^(?:take me to|go to|drive to|find) (?:the |a )?(?:coffee shop|caf[eé])$/.test(
      t,
    )
  )
    return "go to station coffee";
  if (
    /^(?:i want to |i wanna |i'd like to |let me )?work (?:as |at |in )(?:a |an |the )?/.test(
      t,
    )
  ) {
    const role = trades.find(([name]) => t.endsWith(name))?.[1];
    const job = businesses.find(
      (b) =>
        b.role === role ||
        t.endsWith(b.role.toLowerCase()) ||
        t.endsWith(b.name.toLowerCase()),
    );
    if (job) return "work as " + job.role.toLowerCase();
  }
}

// "I wish it was raining", "make it look like a storm", "let it be night".
const skies = [
  [/\b(?:stop|no more|without)(?: the)? (?:rain|raining|fog|storm|thunderstorm|thunder|lightning)\b/, "make it clear"],
  [/\b(?:storm|stormy|thunderstorm|thunder|lightning)\b/, "storm"],
  [/\b(?:rain|rainy|raining|drizzle|pour|pouring|wet)\b/, "make it rain"],
  [/\b(?:sunny|sunshine|clear|dry)\b/, "make it clear"],
  [/\b(?:fog|foggy|mist|misty)\b/, "fog"],
  [/\b(?:sunset|golden hour|evening|dusk)\b/, "sunset"],
  [/\b(?:night|dark|night time|nighttime|midnight)\b/, "night"],
  [/\b(?:day|daytime|daylight|bright|morning|noon)\b/, "day"],
];
// Two wishes in one sentence, such as weather plus a place, need the model.
// One weather and one time of day at most, from the same sentence.
export const wishes = (text) =>
  [skies.slice(0, 5), skies.slice(5)]
    .map((set) => set.find(([pattern]) => pattern.test(text))?.[1])
    .filter(Boolean);
export const compound = (text) =>
  /\b(?:and|then)\b|,/.test(text) &&
  skies.some(([pattern]) => pattern.test(text)) &&
  /\b(?:go|going|head|drive|take|bring|visit)\b/.test(text);
export function sky(text) {
  if (/\b(?:too|so|way too|damn) (?:dark|dim)\b|can't see (?:anything|shit|nothing|the road)/.test(text)) return "day";
  if (/\b(?:too|so|way too|damn) (?:bright|sunny)\b/.test(text)) return "night";
  if (
    !/^(?:i wish|i want|i wanna|i need|i'd like|i would like|make|let|set|change|switch|turn|give|put)\b/.test(text) ||
    !/\b(?:it|it's|weather|time|sky|some|storm|thunderstorm|thunder|lightning)\b/.test(text)
  )
    return;
  return skies.find(([pattern]) => pattern.test(text))?.[1];
}
