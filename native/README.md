# Racer Legends in C++

A translation of the browser game into a native Windows program. It is unfinished: you can drive any car through the whole city, but nobody else is in it yet.

It uses no libraries, only what Windows already has: a window from Win32 and OpenGL 3.3 from the graphics driver. The interface's fonts are inside the program, so `racer.exe` is a single file of about 7 MB.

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
| F11 | Full screen |

## Options

| Option | |
| --- | --- |
| `--region uk\|pk\|in\|us` | Country |
| `--sky Sunny\|Cloudy\|Rain\|Storm\|Fog`, `--time Dawn\|Day\|Evening\|Night` | Weather and time |
| `--car vantor` | Any id from `models.js` |
| `--at x z yaw` | Where to start |
| `--plain` | Without the dashboard |
| `--shot file.ppm --frames 60` | Save a picture and stop |
| `--view x y z  x y z  fov` | Camera and where it looks, for pictures |
| `--forward`, `--turn 0.3` | Hold the accelerator or the wheel, for tests |
| `--bench 600` | Measure that many frames and stop |

## Layout

- `src/` has one file for each JavaScript file, with the same name. `src/glsl/` holds the shaders, copied from the original by `tools/glsl.mjs`.
- `engine/` does what three.js and the browser did: maths, shapes, the renderer, a 2D canvas, fonts, and in `panel` the materials of `shell.css`.
- `platform/` is all that talks to Windows. A second one, on top of Raylib, is planned.
- `tests/golden` asks the original and the port the same questions about the map, routes and collisions, and compares the answers:

```
cmake --build native/build --target golden
node native/tests/golden.mjs uk > golden.txt
native/build/golden.exe uk golden.txt
```

All four countries match: about 338,000 values, none wrong.

## Speed

Measured on a Ryzen 5 8640HS with Radeon 760M graphics, in a 1440 by 810 window: 142 frames a second standing still and 136 driving. The browser version managed about 48, but with traffic, people and the rest of its screen, so the two cannot be compared directly until those are ported.

## Progress

44 of 145 files are finished, about 11,000 of 42,000 lines.

**Finished:** asphalt, billboard, bodywork, car, career, chart, cinema, city, clock-tower, clouds, collisions, countryside, damage, districts, effects, environment, eye, facade, gears, grass, greenery, houses, interceptor, landmarks, mirrors, mode, movement, navigation, network, patrolcar, quarter, rain, rig, river, sites, speedway, sunlight, terrain, venues, water, waterfront, weather, world, wreck

**Partly:** main (driving, kerbs, crashes, damage and the camera), models (the cars, not the garage), roast (the billboard). `hud` draws the map, the dial, the limit, the damage, the time and messages from `hud.css`.

**Left**

- On the road: streetcars, traffic, patrol, sirens, spotlight, cops, clearway, detour, rules, motorbike, ambulance, rescue
- People: people, pedestrian, crowd, fabric, locomotion, strangers, gossip, companion, wardrobe
- On foot and indoors: footpath, explore, passage, interior, flat, home, pub, jeweler, techstore, showroom, computers, station, hideout, jail, courtroom, studio, umbrella
- On the water and in the air: voyage, fleet, marine, terminal, travel, hangar, bushplane, flight, flight-sky, flight-materials
- Lives and events: life, duty, beat, pullover, interview, casebook, docket, summons, hearing, trial, citychase, escape, heist, chains, gunfire, ballistics, activities, events, broadcast, newsroom, stock, street, alley, placards
- Screen: cabin, menu, lobby, phone, apps, computer, minimap, cardesk, fit, warmup
- Sound and speech: engine, storm, voices, speech, microphone, commands, directions, intent, minds, copilot, and the voice and Ara servers

There is no sound, no menu and nothing to save except the dents in your cars.
