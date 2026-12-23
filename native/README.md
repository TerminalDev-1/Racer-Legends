# Racer Legends in C++

A translation of the browser game into a native Windows program. It has the menu, all five lives, traffic and the police, and everything about them that happens in a car. It is unfinished: there are no people yet, so nobody can get out of their car.

It uses no libraries, only what Windows already has: a window from Win32 and OpenGL 3.3 from the graphics driver. The interface's fonts are inside the program, so `racer.exe` is a single file of about 8 MB.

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
| Drag with the mouse | Look around |
| Esc | Menu, to pick another life |
| G | Next car, when you have stopped and nobody is after you |
| Q, Z | On duty: siren, next target |
| 1 to 5, or click | On duty: what to do with whoever you pulled over |
| P, R, H | Pause, start again, show the keys |
| M | Sound on or off |
| F11 | Full screen |

## Lives

- **Civilian** and **Anthropic**: limits, red lights, stop signs, the right side of the road, radar and crashes all count. A police car asks you to pull over. Drive on and it becomes a chase, with spike strips, roadblocks, ramming and boxing in. Getting caught means a night in a cell and a fine in court.
- **Criminal**: every police car that sees you gives chase.
- **Police**: two people are always speeding and one is always wanted. Put the siren on behind them, or stay on them if they run, then check their records and decide. Wrong decisions cost money.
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
| `--press 30Q`, `--press 60#1` | Press a letter or a number in that frame, for pictures |
| `--again 10` | Build the city that many times first, to look for leaks |
| `--bench 600` | Measure that many frames and stop |

## Layout

- `src/` has one file for each JavaScript file, with the same name. `game` and `main` share `main.js`, `alerts` is the part of `hud.css` about the police, and `ledger` is the money and the garage. `src/glsl/` holds the shaders, copied from the original by `tools/glsl.mjs`.
- `engine/` does what three.js and the browser did: maths, shapes, the renderer, a 2D canvas, fonts, sound, and in `panel` the materials of `shell.css`.
- `platform/` is all that talks to Windows. A second one, on top of Raylib, is planned.
- `tests/golden` asks the original and the port the same questions about the map, routes and collisions, and compares the answers:

```
cmake --build native/build --target golden
node native/tests/golden.mjs uk > golden.txt
native/build/golden.exe uk golden.txt
```

All four countries match: about 338,000 values, none wrong.

- `tests/lives` plays every life without a window. A driver speeds, stops, runs, crashes and gets caught, and the police have to do the right thing every time:

```
cmake --build native/build --target lives
native/build/lives.exe
```

246 checks in four countries, none wrong.

- `tests/sounds` plays every sound into a file and checks that it can be heard:

```
cmake --build native/build --target sounds
native/build/sounds.exe folder
```

All 29 are within a few percent of how loud the browser version is.

## Speed

Measured on a Ryzen 5 8640HS with Radeon 760M graphics, in a 1440 by 810 window, with traffic, police and the dashboard: 128 frames a second as a civilian, 123 in the middle of City Chase and 120 on duty. The browser version managed about 48, but with people on the street as well, so the two cannot be compared directly until those are ported.

## Progress

55 of 145 files are finished, about 13,300 of 42,000 lines.

**Finished:** asphalt, billboard, bodywork, car, career, casebook, chart, cinema, city, citychase, clearway, clock-tower, clouds, collisions, countryside, damage, districts, docket, effects, engine, environment, eye, facade, gears, grass, greenery, houses, interceptor, landmarks, lobby, menu, mirrors, mode, movement, navigation, network, patrolcar, quarter, rain, rig, river, rules, sirens, sites, speedway, storm, sunlight, terrain, traffic, venues, water, waterfront, weather, world, wreck

**Partly:** main (everything about driving), patrol, beat and duty (everything that happens from inside a car: officers do not get out, and arrests happen behind a black screen), models (the cars, not the garage), roast (the billboard). `hud` and `alerts` draw what `hud.css` lays out for a driver.

**Left**

- On the road: streetcars, spotlight, cops, detour, motorbike, ambulance, rescue
- People: people, pedestrian, crowd, fabric, locomotion, strangers, gossip, companion, wardrobe
- On foot and indoors: footpath, explore, passage, interior, flat, home, pub, jeweler, techstore, showroom, computers, station, hideout, jail, courtroom, studio, umbrella
- On the water and in the air: voyage, fleet, marine, terminal, travel, hangar, bushplane, flight, flight-sky, flight-materials
- Lives and events: life, pullover, interview, summons, hearing, trial, escape, heist, chains, gunfire, ballistics, activities, events, broadcast, newsroom, stock, street, alley, placards
- Screen: cabin, phone, apps, computer, minimap, cardesk, fit, warmup
- Speech: voices, speech, microphone, commands, directions, intent, minds, copilot, and the voice and Ara servers

There are no voices yet, no way to earn money except as a police officer, and no way to buy a car or fly to another country yet. `--region` picks the country.
