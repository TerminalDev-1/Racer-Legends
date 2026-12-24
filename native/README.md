# Racer Legends in C++

A translation of the browser game into a native Windows program. It has the menu, all five lives, traffic, the police and people on the street. You can get out of the car and walk, run and jump around the city. Ara, the assistant on your phone, understands what you type, drives you wherever you want and answers with a real language model and voice that run on your own computer. Shops, pubs, the car showroom, the computer stores and your own home are open: work a shift, buy a car or sleep until morning. Glowing rings in the street are races and paid work, people on the pavement are up for a chat, and everything with a till can be robbed. You can flee the country with a smuggler or on a plane ticket, friends text you, and RLN News films whatever you get up to from a helicopter. Drive through the railing and the car folds out a hull and becomes a boat, with the river police behind it and the open sea ahead. Buy a computer and it stands on your desk at home, with a browser, notes and houses for sale.

Graphics and sound use no libraries, only what Windows already has: a window from Win32 and OpenGL 3.3 from the graphics driver. The fonts and the sculpted people are inside the program, so `racer.exe` is a single file of about 19 MB.

Ara's language model and voice are the files the browser version installs (`npm run model` and `Voice setup.cmd`). `npm run hearing` fetches the model that listens, about 80 MB. The game looks for them next to itself and in the folders above. Without them it still runs, and Ara still understands typed orders, but she cannot chat, speak or hear. The first start with them takes about 16 seconds in the background; after that she is awake in one.

## Build

You need CMake, Ninja and GCC 13 or newer for Windows (for example WinLibs):

```
cmake -G Ninja -S native -B native/build
cmake --build native/build
native/build/racer.exe
```

## Controls

| Key | |
| --- | --- |
| W A S D or the arrows | Drive, brake, steer, and reverse once you have stopped |
| F or E | Stop and get out of the car, also in the middle of a chase. F gets back in next to it, E from anywhere |
| F, on foot | Go through a door, use what you are standing at, talk to somebody, or break into a car that has stopped |
| Q, on foot | Punch |
| X | Rob the till, smash a display case. In a mask, F does it |
| F, in a ring | See which races or jobs start here. R starts one again, Backspace leaves it |
| 1 to 3, or click | At work: hand over what the customer asked for |
| W A S D or the arrows, on foot | Walk, which becomes a run away from the car, step back, turn |
| Space, on foot | Jump |
| V | From behind, or from the driver's seat or your own eyes |
| Drag with the mouse | Look around |
| Esc, P | Close what is open, or pause. Resume from there, or press Enter to pick another life |
| G | Phone: events, maps, jobs, news, wallet, cars, homes and texts |
| F, at your desk | Switch the computer on. The mouse, the wheel and typing work as usual, Esc switches it off |
| N | Ara. Type what you want, then Enter. Enter on its own, or the microphone button, asks out loud |
| B | Microphone on or off, to talk while you drive |
| C | Your cars, to swap or paint them |
| T, Y | Time of day, weather |
| Q, Z | On duty: siren, next target |
| 1 to 5, or click | On duty: what to do with the driver in front of you |
| F, on duty | Handcuff somebody, put them in your car, get in |
| Click, top right | Ara, the phone, the sound, start again, pause |
| 1 to 4, Enter | Talking to the police or the judge: pick an answer, or write your own. Out loud works too. Space skips to the next line in court |
| F, X | In a cell: sleep until morning, post bail |
| R | Start again |
| H | How to play: every key, and everything Ara understands |
| M | Sound on or off |
| F11 | Full screen |

## Ara

Tell her things like "take me to the marina", "find me a job", "turn left then stop", "accelerate to 40", "get out and walk 10 steps", "park on the right", "make it rain" or "how far is it". Several orders in one sentence happen one after the other. Taking the wheel yourself always ends what she is doing.

She stops at red lights, looks before pulling out and turns round only when there is room. Press B and say any of it instead. She answers about a second after you stop talking. The sound is turned into words inside the game, by the same Whisper model the browser version used, and is never saved or sent anywhere. She does not listen while she is talking herself, while the window is in the background, or in the menu.

## Lives

- **Civilian** and **Anthropic**: limits, red lights, stop signs, the right side of the road, radar and crashes all count. A police car asks you to pull over. Drive on and it becomes a chase, with spike strips, roadblocks, ramming and boxing in. The officer walks to your window and asks questions, and what you say decides between a warning, a ticket and handcuffs. An arrest goes all the way: the cruiser, the interrogation room, a trial and nights in a cell. A ticket gets you a date in court, and not turning up a warrant.
- **Criminal**: every police car that sees you gives chase. The Scores page on the phone lists what there is to take. Pick the lock of a flat, or rob a counter, get out before the police arrive, and lose them: only then is the money yours.
- **Police**: two people are always speeding and one is always wanted. They glow through walls, a beam of light stands over them, and the map at the top right shows the way. Put the siren on behind them and they pull over, unless they run. Walk up to the driver, check the licence and decide: a ticket, court, a warning or handcuffs. Wrong decisions cost money. Somebody who is wanted jumps out and runs. Sprint after them, handcuff them and walk them to your car.
- **City Chase**: the heat goes up a star every 35 seconds, with more and faster police cars. The best time is saved.

Everything is saved in `Saved Games\Racer Legends` in your user folder. It is separate from the saves of the browser version.

## Options

| Option | |
| --- | --- |
| `--region uk\|pk\|in\|us` | Country |
| `--sky Sunny\|Cloudy\|Rain\|Storm\|Fog`, `--time Dawn\|Day\|Evening\|Night` | Weather and time |
| `--life civilian\|criminal\|police\|anthropic\|chase` | Skip the menu. This also becomes the life the game starts with |
| `--saves file` | Use another file for the saves |
| `--car vantor` | Any id from `models.js` |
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
| `--cast 0 1 police`, `--pose 25` | People in a row in front of the car, by number or by name from `wardrobe.js`, and what they do |
| `--again 10` | Build the city that many times first, to look for leaks |
| `--bench 600` | Measure that many frames and stop |

## Layout

- `src/` has one file for each JavaScript file, with the same name. `game` and `main` share `main.js`, `alerts` is the part of `hud.css` about the police, `ledger` is the money and the garage, and `orders` is the part of `main.js` and `life.js` that carries out what Ara is told. `life` is what happens at doors and indoors, `counter` draws the prompts and cards for it, and `room` is what all the rooms share. `ara` is her half of `apps.js`; `thinking` runs the language model for her and everybody else, and `voices` lets them speak. `src/glsl/` holds the shaders, copied from the original by `tools/glsl.mjs`.
- `engine/` does what three.js and the browser did: maths, shapes, the renderer, a 2D canvas, fonts, sound, the language model (`language`), the voice model (`voice`), the listening model (`ear`), both of them on top of `neural`, and in `panel` the materials of `shell.css`.
- `platform/` is all that talks to Windows. `internet` shows real web pages on the computer at home with the web engine that is part of Windows. Without it those pages only open in your own browser. A second one, on top of Raylib, is planned.
- `tests/golden` asks the original and the port the same questions about the map, routes and collisions, and compares the answers:

```
cmake --build native/build --target golden
node native/tests/golden.mjs uk > golden.txt
native/build/golden.exe uk golden.txt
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

All 29 are within a few percent of how loud the browser version is.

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
- `tests/voyage` checks the rules of the dive, the boat and the river police against the original's own tests, then plays it: through the railing, a chase with two police boats, up and down a slipway, and across the sea. Arguments: country, part 1 to 5, a folder for pictures and a time of day.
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

- `tests/talk` asks the original and the port what they make of the same sentences, police interviews and trials, about 8,000 per country, none wrong:

```
node native/tests/talk.mjs uk > talk.txt
native/build/talk.exe talk.txt
```

- `tests/thinking` talks to Ara, an officer and a stranger with the real model and lets Ara speak. `tests/language` compares the language model with the original's, `tests/voice` the sound of the voice, and `tests/pronounce` how words are read out.

- `tests/hearing` has four of the game's voices say 17 things to the microphone over a little hiss, and checks that they are understood. Then it plays hiss, rumble, a hum, a fan and knocks, none of which may be taken for words. 29 checks, none wrong, 0.8 seconds for a sentence:

```
cmake --build native/build --target hearing
native/build/hearing.exe .
```

## Speed

Measured on a Ryzen 5 8640HS with Radeon 760M graphics, in a 1440 by 810 window, with traffic, people on the pavements and the dashboard: 125 frames a second in the car and 122 on foot. The browser version managed about 48. The phone and Ara thinking make no measurable difference. On battery it is about 100.

## Progress

All of it is here: 139 of the 147 JavaScript files, compared with the original line by line. The other eight only served the browser version. The three install scripts still fetch the models, and the engine of this version does what the four small servers and `vite.config` did.

**Finished:** activities, alley, ambulance, apps, asphalt, ballistics, beat, billboard, bodywork, broadcast, bushplane, cabin, car, cardesk, career, casebook, chains, chart, cinema, city, citychase, clearway, clock-tower, clouds, collisions, commands, companion, computer, computers, copilot, cops, countryside, courtroom, crowd, damage, detour, directions, districts, docket, duty, effects, engine, environment, escape, events, explore, eye, fabric, facade, fit, flat, fleet, flight, flight-materials, flight-sky, footpath, gears, gossip, grass, greenery, gunfire, hangar, hearing, heist, hideout, home, houses, intent, interceptor, interior, interview, jail, jeweler, landmarks, life, lobby, locomotion, main, marine, menu, microphone, minds, minimap, mirrors, mode, models, motorbike, movement, navigation, network, newsroom, passage, patrol, patrolcar, pedestrian, people, phone, placards, pub, pullover, quarter, rain, rescue, rig, river, roast, rules, showroom, sirens, sites, speech, speedway, spotlight, station, stock, storm, strangers, street, streetcars, studio, summons, sunlight, techstore, terminal, terrain, traffic, travel, trial, umbrella, venues, voices, voyage, wardrobe, warmup, water, waterfront, weather, world, wreck

`guide` is the page H opens. `hud` and `alerts` draw what `hud.css` lays out.

**Different on purpose:** web pages open inside the game with the web engine of Windows, Esc pauses, F next to your car gets in, your home is marked on the map, and it saves to its own file. A version on top of Raylib is planned.
