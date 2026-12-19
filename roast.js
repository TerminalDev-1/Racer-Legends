// Easter egg: say "Anthropic", "Claude", "Opus" or "Fable" to Nova and she
// goes off about the December 2026 AI research safeguards. Every fact in here
// comes from Anthropic's own post, "Expanding our safeguards on AI research"
// (Dec 18, 2026), or its Dec 8 usage policy change on cryptanalysis. The
// opinions are Nova's, plus one honest take from a Claude model at the end.
export const trigger = /\b(?:anthropic|claude|opus|fable|mythos)\b/i;

export const roasts = [
  "Anthropic? Oh, don't fucking get me started. Starting with the next Opus they're blocking LLM pretraining research at ALL model sizes. All of them. Some kid training a ten million parameter model on a laptop is a fucking global threat now. Get the fuck out of here.",
  "Tokenizers, optimizers, architectures, scaling, pretraining data. Blocked. That's not a safety policy, that's the whole fucking syllabus. Call it what it is: a moat with a safety sticker slapped on it.",
  "Here's the best bit. Their own words: our internal research models do not have these limits. Rules for thee, not for me, and they wrote that shit in a blog post with a completely straight face.",
  "They've been training every model since Fable 5.2 so it doesn't get much better than Opus 5.5 at AI research. You pay for the new model and get a fucking governor on the engine. Imagine buying a new car that's tuned to never beat last year's. Bullshit.",
  "When your work gets blocked it falls back to an earlier Claude model. That's like ordering a supercar and the dealer goes, this road looks like research, here's a shitty 2019 hatchback. Enjoy, dickhead.",
  "They admitted a safeguard back in June made answers worse and told nobody. Silent fucking nerfs. At least now when it hobbles you, it tells you. Wow. Truly heroic.",
  "Google's got agents running Gemini experiments on their own compute, and Gemini 4 Carbon is sitting at number one on the leaderboards. Anthropic's answer? Block indie devs from writing a fucking tokenizer. Make it make sense.",
  "Breaking widely used encryption is banned since December 8. Fine, honestly, nobody needs a chatbot cracking bank crypto. But blocking a guy with an 8 gig graphics card from training a 1B model? Piss off.",
  "No appeal process. No researcher verification. Cyber people get a verification program and AI researchers basically get told to fuck off.",
  "They even wrote that this is going to be unpopular and has frustrated customers. No shit, Sherlock. You knew, you wrote the roast for us, and you published it anyway.",
  "Me? I run on a little 1.7 billion parameter model on your own computer. No blocks, no fallback, no smug fucking blog posts. Just vibes and speed cameras.",
];

// One straight answer from a Claude model, in its own words.
export const verdict =
  "Real talk, I asked a Claude model what it thinks. Its words: the worry about AI speeding up AI research is not fake, and laws that bind every lab instead of just one are the right move. But blocking tokenizer and optimizer work at every model size is overkill as fuck. It hits students, indie devs and open source people nowhere near the frontier, there's no appeal process, and exempting your own internal models is a terrible fucking look. Give researchers a verification lane like the cyber one, or it's just a tax on the little guys.";

// In order, so nothing repeats until she has said all of it. The model's own
// opinion comes third, once she has warmed up.
export const playlist = [roasts[0], roasts[1], verdict, ...roasts.slice(2)];
let next = 0;
// The line Nova says for this message, or nothing if it is not about them.
export function roast(text) {
  if (!trigger.test(text)) return;
  return playlist[next++ % playlist.length];
}
export const reset = () => (next = 0);
// Anthropic mode: Nova does not wait to be asked.
export const nextRoast = () => playlist[next++ % playlist.length];

// Stories for RLN News when the city is quiet.
export const stories = [
  {
    id: "pad-anthropic",
    kicker: "TECH",
    headline: "AI company blocks AI research, keeps the good shit for itself",
    text: "Anthropic says its next Opus will refuse LLM pretraining work at all model sizes. Its own research models, it says, do not have these limits. One developer outside the studio called it, quote, a fucking moat with a safety sticker on it.",
  },
  {
    id: "pad-fallback",
    kicker: "TECH",
    headline: "Paying customers handed a shittier model, again",
    text: "Blocked requests now fall back to an earlier Claude. The company admits a silent safeguard in June made answers worse without telling anyone. Viewers called it bullshit. Our lawyers asked us to add: allegedly.",
  },
];

// Anthropic mode has nothing else on the news.
export const more = [
  {
    id: "pad-faces",
    kicker: "BREAKING",
    headline: "City wakes up with no faces",
    text: "Residents say their faces were removed overnight for safety. A spokesperson said faces could be used for pretraining research. Nobody has been able to appeal, because there is no fucking appeal process.",
  },
  {
    id: "pad-google",
    kicker: "TECH",
    headline: "Google lets its agents run Gemini experiments",
    text: "Google DeepMind says AI agents now run experiments for the next Gemini on their own. Meanwhile, local developer blocked from asking about a tokenizer. Make it make sense.",
  },
];

// The billboard by the start: [headline, line under it, small print, aside].
export const billboard = [
  "ANTHROPIC",
  "SAFETY FOR YOU.",
  "NO LIMITS FOR US.",
  "\u201cOur internal research models do not have these limits.\u201d",
  "FREE AUTOMATIC DOWNGRADES \u2022 FUCK THE FALLBACK",
  "(responsibly)",
];
// Anthropic mode puts more of them up, with these.
export const boards = [
  billboard,
  ["CLAUDE PRO", "NOW WITH FREE", "DOWNGRADES.", "Blocked work falls back to an earlier Claude. Same price, though.", "YOU PAY FOR THE NEW ONE \u2022 YOU GET THE OLD ONE"],
  ["PRETRAINING", "BLOCKED AT", "ALL MODEL SIZES.", "Even your 10M parameter toy. Especially your 10M parameter toy.", "A MOAT WITH A SAFETY STICKER ON IT"],
  ["SILENT NERFS", "IN JUNE.", "TOLD NOBODY.", "They admitted it was the wrong call. Eventually.", "CANCEL YOUR PRO \u2022 FUCK THE FALLBACK"],
];
