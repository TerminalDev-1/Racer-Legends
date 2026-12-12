import { businesses } from "./career.js";

// Keep common requests predictable. Longer, less structured requests go to Qwen.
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
    return "go to pacific coffee";
  if (/^(?:i want to |let me )?work (?:as |at )(?:a |an |the )?/.test(t)) {
    const job = businesses.find(
      (b) =>
        t.endsWith(b.role.toLowerCase()) || t.endsWith(b.name.toLowerCase()),
    );
    if (job) return "work as " + job.role.toLowerCase();
  }
}

// "I wish it was raining", "make it look like a storm", "let it be night".
const skies = [
  [/\b(?:stop|no more|without)(?: the)? (?:rain|raining|fog|storm)\b/, "make it clear"],
  [/\b(?:rain|rainy|raining|storm|stormy|drizzle|pour|pouring|wet)\b/, "make it rain"],
  [/\b(?:sunny|sunshine|clear|dry)\b/, "make it clear"],
  [/\b(?:fog|foggy|mist|misty)\b/, "fog"],
  [/\b(?:sunset|golden hour|evening|dusk)\b/, "sunset"],
  [/\b(?:night|dark|night time|nighttime|midnight)\b/, "night"],
  [/\b(?:day|daytime|daylight|bright|morning|noon)\b/, "day"],
];
export function sky(text) {
  if (
    !/^(?:i wish|i want|i wanna|i need|i'd like|i would like|make|let|set|change|switch|turn|give|put)\b/.test(text) ||
    !/\b(?:it|it's|weather|time|sky|some)\b/.test(text)
  )
    return;
  return skies.find(([pattern]) => pattern.test(text))?.[1];
}

export function shortlist(text, keys) {
  const words = text.toLowerCase().match(/[a-z0-9]+/g) ?? [];
  if (/^(what|which|why|how|who|where|tell me|explain|are there)\b/i.test(text))
    return [];
  const terms = new Set(
    words.filter(
      (w) =>
        w.length > 2 &&
        !["open", "make", "get", "turn", "the", "take"].includes(w),
    ),
  );
  const related = [
    [/coffee|cafe|drink|latte/, "coffee barista"],
    [/hotel|stay|sleep/, "hotel concierge"],
    [/work|shift|job|earn|hire/, "jobs work"],
    [/money|balance|paid|cash/, "wallet"],
    [/storm|rain|drizzle|wet/, "rain"],
    [/sunny|sunshine|clear/, "clear"],
    [/sea|water|ocean|coast|beach/, "marina pier ocean"],
    [/dark|evening|night/, "night sunset"],
    [/trip|directions|navigate|lost/, "maps"],
    [/view|camera/, "person"],
  ];
  for (const [pattern, add] of related)
    if (pattern.test(words.join(" ")))
      add.split(" ").forEach((w) => terms.add(w));
  const score = (tool) =>
    tool.split(" ").reduce((s, w) => s + Number(terms.has(w)), 0);
  const relevant = keys
    .filter((k) => score(k))
    .sort((a, b) => score(b) - score(a));
  if (!/job|work|shift|hire|employ|career|barista|teller/.test(words.join(" ")))
    return relevant.filter((k) => !k.startsWith("work as")).slice(0, 6);
  return relevant.slice(0, 8);
}
