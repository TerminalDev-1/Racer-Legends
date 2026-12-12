# Hand Drive

An open-world driving game on the Pacific Coast. Drive, walk, work shifts and talk to the car. Speech recognition and the in-game assistant run entirely on your own computer.

Built with three.js, [Whisper](https://github.com/openai/whisper) (through faster-whisper) and Qwen3 0.6B (through node-llama-cpp).

## Start

On Windows, launch **Play Hand Drive.cmd**. The first start installs the packages and the voice model.

For a manual setup you need Node 24 and Python 3.12 or newer:

```
npm ci
"Voice setup.cmd"
npm run model
npm run dev -- --host 127.0.0.1 --port 5182
```

`npm run model` is optional. It downloads and verifies the official [Qwen3 0.6B Q8_0 GGUF](https://huggingface.co/Qwen/Qwen3-0.6B-GGUF) for open conversation with Nova. Voice and Nova need the local Vite server, so a static `dist` folder has neither.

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

Trips, jobs, money, police and weather answers come straight from the game state. The language model only handles loose phrasing and small talk, and it can make mistakes there.

## Police

- The limit is 55 mph. Speeding costs $25, or $60 above 85 mph, and a patrol car pulls you over.
- Stop and hold still for three seconds to end a stop.
- Keep driving and it becomes a pursuit with a second cruiser. Getting caught costs another $45. Stay more than 170 m ahead and they lose you.
- Patrols also show up unannounced, alternating between a random check and a mistaken-identity pursuit.

## Jobs

Pick a shift in Jobs or ask Nova. Go in with **F**, walk to the counter and match three customer requests to get paid. Wallet keeps your balance and history in the browser.

## Development

`npm test` runs the test suite. `tests/speech/speech-check.html` on the dev server plays synthetic voice samples through the real audio pipeline.

Copyright © 2026 Talmeez Ahmad
