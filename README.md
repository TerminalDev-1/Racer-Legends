# Hand Drive

An open-world driving game on the Pacific Coast. Drive, walk, work shifts and talk to the car. Speech recognition and the in-game assistant run entirely on your own computer.

Built with three.js, [Whisper](https://github.com/openai/whisper) (through faster-whisper) and [LFM3 1.7B](https://huggingface.co/LiquidAI/LFM3-1.7B-GGUF) (through node-llama-cpp).

## Start

On Windows, launch **Play Hand Drive.cmd**. The first start installs the packages and the voice model.

For a manual setup you need Node 24 and Python 3.12 or newer:

```
npm ci
"Voice setup.cmd"
npm run model
npm run dev -- --host 127.0.0.1 --port 5182
```

`npm run model` is optional. It downloads and verifies the official LFM3 1.7B GGUF (1.05 GB) from Liquid AI, which runs Nova, the police officers and dispatch on the CPU. The very first start reads each character's instructions once, which takes about 35 seconds in the background. Later starts take about four. Without the model, direct commands still work and the police follow a script. Voice and Nova need the local Vite server, so a static `dist` folder has neither.

## Controls

| Key | Action |
| --- | --- |
| W / S, A / D | Drive and brake, steer |
| E | Get out or back in |
| F | Enter a shop, work at the counter |
| G | Phone |
| V | First or third person |
| T / Y | Change time / weather |
| H | List of voice commands |

The Camera button steers with your right hand through the webcam.

## Voice

Turn on **Voice** and talk normally: "get out", "turn right, then speed up to 60", "take me to the marina". Whisper `base.en` transcribes each sentence on the CPU. Driving commands act at once and everything else goes to Nova. Audio never leaves the computer.

## Nova

Nova is the co-pilot. Ask for a place or a job and the car drives there by itself, with the phone closed. During every trip Nova announces the distance and arrival time, checks the job board, counts down the last stretch and speaks up when the police get involved. Say "take that job" to accept the latest find.

Trips, jobs, money, police and weather answers come straight from the game state. LFM3 handles loose phrasing, requests with several parts ("make it foggy and head to Old Town") and small talk. It acts by calling tools: drive to a place, find or take a job, change the sky, set a speed or operate the car. Calls are checked before they run. Small talk can still contain mistakes.

## Police

- The limit is 55 mph. Speeding costs $25, or $60 above 85 mph, and a patrol car pulls you over.
- Pull over and an officer gets out, walks to your window and talks to you. Answer by voice, by typing or with a button. The officer runs on LFM3 and ends the stop with a tool: look up your record, write a ticket, give a warning or let you go.
- Insults and lies about your record cost an extra $30. Apologies and honest answers never do.
- Keep driving and it becomes a pursuit with a second cruiser. Dispatch picks between a spike strip, a roadblock, ramming and boxing you in. It remembers what worked on you, also after a restart, and drops tactics that keep failing.
- Change lanes to miss the spikes, or take the gap beside a roadblock. Get out of the car and the officers chase you on foot. Hiding in a shop for about 15 seconds shakes them off.
- Getting caught costs another $45. Stay more than 170 m ahead and they lose you.
- Patrols also show up unannounced, alternating between a random check and a mistaken-identity pursuit.
- Sirens, radio chatter, doors, footsteps and impacts come from where they happen, and get quieter while someone talks or the microphone listens.

## Jobs

Pick a shift in Jobs or ask Nova. Go in with **F**, walk to the counter and match three customer requests to get paid. Wallet keeps your balance and history in the browser.

## Development

`npm test` runs the test suite. `tests/speech/speech-check.html` on the dev server plays synthetic voice samples through the real audio pipeline.

Copyright © 2026 Talmeez Ahmad
