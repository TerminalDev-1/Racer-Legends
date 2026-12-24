# How Racer Legends is built

What there is to do in the game is in the [main README](../README.md). This page is about the program.

Graphics and sound use no libraries, only what Windows already has: a window from Win32 and OpenGL 3.3 from the graphics driver. The fonts and the sculpted people are inside the program, so `racer.exe` is a single file of about 26 MB.

`npm ci` and `npm run ara` fetch what Ara needs: her language model, the voices and the model that listens. The game looks for them next to itself and in the folders above. Without them it still runs, and Ara still understands typed orders, but she cannot chat, speak or hear. The first start with them takes about 16 seconds in the background; after that she is awake in one.

## Build

You need CMake, Ninja and GCC 13 or newer for Windows (for example WinLibs):

```
cmake -G Ninja -S native -B native/build
cmake --build native/build
native/build/racer.exe
```

## The installer

```
cmake --build native/build --target installer
```

This writes `native/build/RacerLegendsSetup.exe`, about 27 MB: the game, ONNX Runtime and the voices, packed behind the program that installs them. It needs `npm ci` first. The code is in `setup`: `setup.cpp` is the window, `install.cpp` what happens to the computer, `parcel.cpp` the packing. Without the packed files the same program is the uninstaller.

The game goes to `%LOCALAPPDATA%\Programs\Racer Legends`. The three models are linked when they are on the same disk, so they take no room twice, copied from another disk, or downloaded and checked against their fingerprint. A download that breaks off goes on where it stopped.

| Option | |
| --- | --- |
| `--quiet` | No window |
| `--no-shortcut`, `--no-ara` | Leave out the desktop shortcut or the models |
| `--into folder` | Another folder |
| `--remove` | Uninstall |
| `--bare`, `--mirror http://127.0.0.1:port` | For tests: no shortcuts and no entry in Windows; models from a server on this computer |

The icon is drawn by `setup/icon.cpp`. After changing it, build `draw-icon` and run `native/build/draw-icon.exe native/assets/racer.ico`.

## A new version

1. Raise the version in `project(...)` at the top of `CMakeLists.txt`.
2. Build the installer, commit and push.
3. `gh release create v1.2.3 native/build/RacerLegendsSetup.exe --title "Racer Legends 1.2.3" --notes "What is new"`

The tag has to be `v` and the version, and the file has to keep its name: that is what **Check for updates** looks for. It takes nothing from another address, and nothing whose fingerprint differs from the one GitHub gives.

## Controls

They are in the [README of the game](../README.md#controls), and H shows them while you play.

## Ara

Tell her things like "take me to the marina", "find me a job", "turn left then stop", "accelerate to 40", "get out and walk 10 steps", "park on the right", "make it rain" or "how far is it". Several orders in one sentence happen one after the other. Taking the wheel yourself always ends what she is doing.

She stops at red lights, looks before pulling out and turns round only when there is room. Press B and say any of it instead. She answers about a second after you stop talking. The sound is turned into words inside the game, by the Whisper model, and is never saved or sent anywhere. She does not listen while she is talking herself, while the window is in the background, or in the menu.

## Lives

- **Civilian** and **Anthropic**: limits, red lights, stop signs, the right side of the road, radar and crashes all count. A police car asks you to pull over. Drive on and it becomes a chase, with spike strips, roadblocks, ramming and boxing in. The officer walks to your window and asks questions, and what you say decides between a warning, a ticket and handcuffs. An arrest goes all the way: the cruiser, the interrogation room, a trial and nights in a cell. A ticket gets you a date in court, and not turning up a warrant.
- **Criminal**: every police car that sees you gives chase. The Scores page on the phone lists what there is to take. Pick the lock of a flat, or rob a counter, get out before the police arrive, and lose them: only then is the money yours.
- **Police**: two people are always speeding and one is always wanted. They glow through walls, a beam of light stands over them, and the map at the top right shows the way. Put the siren on behind them and they pull over, unless they run. Walk up to the driver, check the licence and decide: a ticket, court, a warning or handcuffs. Wrong decisions cost money. Somebody who is wanted jumps out and runs. Sprint after them, handcuff them and walk them to your car.
- **City Chase**: the heat goes up a star every 35 seconds, with more and faster police cars. The best time is saved.

Everything is saved in `Saved Games\Racer Legends` in your user folder.

## Options

| Option | |
| --- | --- |
| `--region uk\|pk\|in\|us` | Country |
| `--sky Sunny\|Cloudy\|Rain\|Storm\|Fog`, `--time Dawn\|Day\|Evening\|Night` | Weather and time |
| `--life civilian\|criminal\|police\|anthropic\|chase` | Skip the menu. This also becomes the life the game starts with |
| `--feed address` | Look for updates there, for a test |
| `--saves file` | Use another file for the saves |
| `--car vantor` | Any id from `src/models-data.hpp` |
| `--at x z yaw` | Where to start |
| `--plain` | Without the dashboard |
| `--shot file.ppm --frames 60` | Save a picture and stop |
| `--reel 300 2` | With `--shot`: also save every second frame from the 300th on |
| `--view x y z  x y z  fov` | Camera and where it looks, for pictures |
| `--forward`, `--turn 0.3` | Hold the accelerator or the wheel, for tests |
| `--menu 1` to `--menu 5` | The menu with that life picked, for pictures |
| `--press 30Q`, `--press 60#1` | Press a letter or a number in that frame, for pictures. `30_` is the space bar and `30+` is Enter. One key each, so repeat it for more |
| `--enter 101`, `--stand x z` | Start inside the nearest place of that kind, by its number in `career.hpp` (99 is the pub), and at that spot in there |
| `--page maps` | The phone open on that page: home, maps, jobs, wallet, cars or nova |
| `--say 30 "go to the marina"` | Something for Ara, in that frame |
| `--talk` | With `--shot`: wake up her language model, voice and hearing as well |
| `--hear 30 file.f32` | With `--talk`: play a recording into the microphone from that frame on. It holds 32-bit numbers, 16,000 a second. Tests never open the real microphone |
| `--cast 0 1 police`, `--pose 25` | People in a row in front of the car, by number or by name from `wardrobe.cpp`, and what they do |
| `--again 10` | Build the city that many times first, to look for leaks |
| `--bench 600` | Measure that many frames and stop |

## Layout

- `src/` is the game. `game` moves the player and the camera, and `life` is what happens at doors and indoors. `orders` carries out what Ara is told, `ledger` is the money and the garage, and `counter`, `hud`, `alerts` and `guide` draw what is on the screen. `room` is what all the rooms share. `ara` is Ara herself; `thinking` runs the language model for her and everybody else, and `voices` lets them speak. `src/glsl/` holds the shaders.
- `engine/` knows nothing about the game: maths, shapes, the renderer, a 2D canvas, fonts, sound, the language model (`language`), the voice model (`voice`), the listening model (`ear`), both of them on top of `neural`, and in `panel` the white slabs and keys everything on the screen is made of.
- `platform/` is all that talks to Windows. `internet` shows real web pages on the computer at home with the web engine that is part of Windows. Without it those pages only open in your own browser. A second one, on top of Raylib, is planned.
- `tests/golden` asks 78,000 questions about the map, routes and collisions, and compares the answers with those of the browser game this one began as. They are kept in `tests/answers`:

```
cmake --build native/build --target golden
native/build/golden.exe uk native/tests/answers/golden-uk.gz
```

All four countries match: about 338,000 values, none wrong.

- `tests/lives` plays every life without a window. A driver speeds, stops, runs, crashes and gets caught, and the police have to do the right thing every time. It also walks, jumps and spends a minute on a busy pavement:

```
cmake --build native/build --target lives
native/build/lives.exe
```

276 checks in four countries, none wrong.

- `tests/sounds` plays every sound into a file and checks that it can be heard:

```
cmake --build native/build --target sounds
native/build/sounds.exe folder
```

29 sounds, none too quiet.

- `tests/away` plays the ways out of the country: the cab, or the van in an alley followed by the gunfight, or a plane ticket. Arguments: country, life, part 1, 2 or 3, and a folder for pictures.
- `tests/crash` drives into other cars: the driver gets out, an officer helps, the ambulance finds its way and the medics take over. Arguments: country, life, part 1 (the rules alone), 2 (somebody is hurt), 3 (somebody is fine) or a speed in km/h, to see whether the police get there, and a folder for pictures.
- `tests/shift` is a shift with the police: the map and the siren, a talk at the roadside, and a chase on foot that ends in the back of the car. Arguments: country, part 1, 2 or 3, a folder for pictures and a time of day.
- `tests/screens` uses the phone the way a finger would: it answers texts, reads the news while a robbery and a chase make it, visits the studio and switches on the TV at home. Arguments: country, life, part 1 (texts), 2 (speech bubbles in Anthropic mode) or 3 (news, for a life the police leave alone), and a folder for pictures.
- `tests/orders` rides along with Ara without drawing anything. She has to drive to every place there is, take every job, and do what she is told; it also taps and types on the phone. A country can be split into four parts and the orders, to run at the same time:

```
cmake --build native/build --target orders
native/build/orders.exe uk
native/build/orders.exe uk orders
```

331 checks in four countries, none wrong.

- `tests/orders uk life` opens the pages over the game, pauses, has the car repaired at the Garage and jumps out in the middle of a chase: 20 checks per country.
- `tests/voyage` checks the rules of the dive, the boat and the river police one by one, then plays it: through the railing, a chase with two police boats, up and down a slipway, and across the sea. Arguments: country, part 1 to 5, a folder for pictures and a time of day.
- `tests/desk` buys a computer and uses it: the windows, the browser, a search, notes that are kept, the bank, the news and a house, and then the Homes and Events apps on the phone. It never opens a real web page. Arguments: country, mac or win, and a folder for pictures.
- `tests/doors` walks into one of every kind of place, checks that everything in there can be reached on foot, works a shift in every shop, buys a car and a computer, and goes to bed:

```
cmake --build native/build --target doors
native/build/doors.exe uk
```

393 checks in four countries, none wrong.

- `tests/custody` gets stopped, runs, is arrested, questioned, tried and locked up, and comes out again, with three kinds of answers. It also goes to a hearing, misses one, and starts over in the middle of everything. The six parts can run at the same time, and a folder at the end gets pictures:

```
cmake --build native/build --target custody
native/build/custody.exe uk 0
```

340 checks in four countries, none wrong.

- `tests/jobs` starts every race and job from its ring and plays it to the result, talks to people, throws a punch, steals a car, robs every kind of place and gets away with it. The seven parts can run at the same time, and a folder at the end gets pictures:

```
cmake --build native/build --target jobs
native/build/jobs.exe uk civilian 0
native/build/jobs.exe uk criminal 6
```

- `tests/talk` does the same for sentences, police interviews and trials, about 8,000 per country, none wrong:

```
native/build/talk.exe native/tests/answers/talk-uk.gz
```

- `tests/thinking` talks to Ara, an officer and a stranger with the real model and lets Ara speak. `tests/language` compares the language model with llama.cpp, `tests/voice` the sound of the voice, and `tests/pronounce` how words are read out.

- `tests/hearing` has four of the game's voices say 17 things to the microphone over a little hiss, and checks that they are understood. Then it plays hiss, rumble, a hum, a fan and knocks, none of which may be taken for words. 29 checks, none wrong, 0.8 seconds for a sentence:

```
cmake --build native/build --target hearing
native/build/hearing.exe .
```

## Speed

Measured on a Ryzen 5 8640HS with Radeon 760M graphics, in a 1440 by 810 window, with traffic, people on the pavements and the dashboard: 125 frames a second in the car and 122 on foot. The browser version managed about 48. The phone and Ara thinking make no measurable difference. On battery it is about 100.

## Plans

A second version of `platform/` on top of Raylib.
