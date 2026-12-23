#pragma once
// Copied from roast.js by tools/data.mjs.
inline const char* const roasts[] = {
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
    "Me? I run on a little 1.7 billion parameter model on your own computer. No blocks, no fallback, no smug fucking blog posts. Just vibes and speed cameras."};
inline const char* const verdict = "Real talk, I asked a Claude model what it thinks. Its words: the worry about AI speeding up AI research is not fake, and laws that bind every lab instead of just one are the right move. But blocking tokenizer and optimizer work at every model size is overkill as fuck. It hits students, indie devs and open source people nowhere near the frontier, there's no appeal process, and exempting your own internal models is a terrible fucking look. Give researchers a verification lane like the cyber one, or it's just a tax on the little guys.";
// Name, two lines, quote, small print and an aside.
inline const char* const boards[][6] = {
    {"ANTHROPIC", "SAFETY FOR YOU.", "NO LIMITS FOR US.", "“Our internal research models do not have these limits.”", "FREE AUTOMATIC DOWNGRADES • FUCK THE FALLBACK", "(responsibly)"},
    {"CLAUDE PRO", "NOW WITH FREE", "DOWNGRADES.", "Blocked work falls back to an earlier Claude. Same price, though.", "YOU PAY FOR THE NEW ONE • YOU GET THE OLD ONE", nullptr},
    {"PRETRAINING", "BLOCKED AT", "ALL MODEL SIZES.", "Even your 10M parameter toy. Especially your 10M parameter toy.", "A MOAT WITH A SAFETY STICKER ON IT", nullptr},
    {"SILENT NERFS", "IN JUNE.", "TOLD NOBODY.", "They admitted it was the wrong call. Eventually.", "CANCEL YOUR PRO • FUCK THE FALLBACK", nullptr}};
