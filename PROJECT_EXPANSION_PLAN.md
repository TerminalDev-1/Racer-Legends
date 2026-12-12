# Racer Legends: project expansion plan

This is the spec for the next build session. It was written on 12 December 2026 from Talmeez's own description. The original brief is retained below. The December build uses Kingston upon Thames in place of Pacific Coast, with Lahore first, then Mumbai and New York. See README.md for controls and travel. The cities share a stylised street grid. The motorway and its slip roads use sampled lanes.

**For the agent picking this up:**

- "Asked for" is what Talmeez wants. Build that in full.
- "Suggestion" is an idea from the agent who wrote this file. Use it, change it or drop it.
- Section 7 lists what Talmeez has not decided. Ask about the items marked **blocking** before building the part they affect.
- Read `README.md` first for how the game works today.

## 1. The idea

The game grows from one coastal city into a world you can travel. The home map becomes the UK, with a highway and open roads out of town. You drive to the airport, buy a ticket, board a plane with other passengers and fly to another country.

## 2. Small changes to do first

These stand alone and are quick.

### 2.1 Remove the camera option

**Asked for:** the camera option goes away.

This is the **Camera** button in the bottom bar, which steers the car with your hand through the webcam. It is not the V key, which switches between first and third person. That stays.

Where it lives:

- `index.html`: the `#camera` button and the `#tracking` preview
- `camera.js`, `gesture.js` and `gesture.test.js`
- `main.js`: `hand(now)`, `resetHand()` and `stopCamera()`
- `microphone.js`: `stopCamera()` and the lines that disable `#camera`
- `style.css`: rules for `#camera`, `#tracking` and `#view`
- `package.json`: `@mediapipe/tasks-vision`, plus its entries in `README.md` and `THIRD_PARTY_NOTICES.md`

### 2.2 Remove the Stop button

**Asked for:** no Stop button in the bottom bar.

Remove only the button (`#stop` in `index.html`, its handler in `main.js` and its CSS). Saying "stop" and Nova's stop tool must keep working.

### 2.3 F gets you out of the car

**Asked for:** when you are in the car, F gets you out.

Today E gets you in and out, and F only works on foot, for doors, counters and the bunk. In `main.js`, `KeyF` calls `life.interact()` and `KeyE` maps to `Enter` or `Exit`.

- In the car, F does what `Exit` does now, including braking to a stop first.
- On foot, F keeps its current job.
- Update the key hints at the bottom left (`keyTips` in `main.js`), the in-game guide in `index.html` and the controls table in `README.md`.

**Suggestion:** F next to your car also gets you back in, unless you are standing at a door.

## 3. The UK map

**Asked for:** the home map becomes England, UK. Talmeez named Kingston as the place to base it on.

What it needs:

- British streets, buildings, shop fronts and street furniture in place of the Californian coast look.
- **Driving on the left.** This reaches a long way: traffic lanes (`traffic.js`), routes and autopilot (`navigation.js`, `directions.js`), parking, where police pull up and which window the officer walks to (`patrol.js`), sign positions (`landmarks.js`) and the driver's seat (`cabin.js`).
- British road signs: round, with a red ring. Speeds are in mph in the UK, so the speedometer stays as it is.
- British police cars, uniforms and wording.
- Pounds instead of dollars while in the UK.
- New place names for Nova. Her places, examples and facts are in `minds.js` and `companion.js`, and `places` in `navigation.js` feeds most of the game.

Jobs, robberies, the apartment, police interviews, jail and Nova all have to keep working on the new map.

## 4. Highway and open roads

**Asked for:** a highway, and open roads.

- A highway you can join and leave by slip roads, with several lanes each way, a central barrier and faster traffic.
- Open roads outside the city, with long stretches and real bends, where the car can stretch its legs.
- The highway links the city to the airport.

What to know before starting:

- Today's map is a strict grid. `road()`, `snap()`, `zone()` and the route planner in `navigation.js` all assume straight roads every 120 m. Curved roads and slip roads need a proper road network, with nodes and lanes. Traffic, police, autopilot, signs and the GPS map should all read from it.
- Build that network first. The UK map, the highway and the airport roads all depend on it.
- The car reaches 302 mph, so the roads have to be long, and scenery has to load ahead of the player.
- Speed limits belong to each road, as they do now. Keep the current rule: at or under the limit nobody gets pulled over.

## 5. The airport

**Asked for:** an airport you can go to, buy a ticket at, and board a plane with other passengers.

How it should play:

1. Drive there by the highway, or ask Nova to take you.
2. Park and walk into the terminal.
3. Pick a destination and pay for a ticket from your wallet. If you cannot afford it, you cannot fly.
4. Walk to the gate. Other passengers are walking, queueing and waiting there too.
5. Board along with the other passengers and take your seat.
6. Take off, fly and land.
7. Walk out of the airport in the new country and start exploring.

Flying back home works the same way.

Useful existing parts: `interior.js`, `jeweler.js` and `home.js` for walk-in rooms, `crowd.js` and `pedestrian.js` for people, `career.js` for the wallet, and `phone.js` and `apps.js` for a possible ticket app.

**Suggestions:**

- Nova reacts to the trip and chats during the flight.
- A window seat with the ground falling away at take-off.
- The flight also covers the loading time of the next map.

## 6. Other countries

**Asked for:** flights to another continent or country. Talmeez named New York, Pakistan and India as examples.

- Each destination is a real place you can walk and drive around, not only a name on a ticket.
- Each one needs its own look: buildings, signs, traffic, police, currency and weather.
- Driving side differs. The UK, Pakistan and India drive on the left, and New York drives on the right. Make it a setting of each map.
- Only one country should be loaded at a time.

**Suggestion:** describe each country in one data file (roads, places, shops, limits, driving side, currency, police), so a new destination is mostly new data instead of new code. Finish the UK and one destination completely before adding more.

## 7. Open decisions

1. **Blocking for the map:** is Kingston meant as Kingston upon Thames, in south-west London? It came through voice dictation, and "or the UK" was also mentioned.
2. **Blocking for the map:** does the UK replace Pacific Coast, or does the current city stay as a place you can fly to?
3. **Blocking for destinations:** which one comes first: New York, Pakistan or India? For Pakistan and India, which city?
4. What does a ticket cost? A shift pays $55 to $100 today.
5. Do you have a car at the destination, and is it your own or a rental?
6. Does E still get you in and out once F does it, or does it go away?
7. What happens if you go to the airport while the police are after you?

## 8. Suggested order

1. The small changes in section 2
2. The new road network, with today's features running on it
3. The UK map
4. The highway and open roads
5. The airport: terminal, ticket, passengers and boarding
6. The flight and the first destination
7. The remaining destinations

Each step should end with a game that works, is tested and is pushed.

## 9. Rules that still apply

- Finish what is described here completely, and add nothing that was not asked for without checking first.
- Nothing important depends on chance. If something should happen, it happens every time.
- Test in the real game, look at screenshots honestly, and fix visible flaws before showing the result. `npm test` and `npm run build` must pass.
- Talmeez plays in Firefox, so check there as well as in Chromium.
- Keep the frame rate close to 60 fps while Nova is talking. The language model shares the CPU with the game.
- Do not lose the player's save (`pacific-career-v1` and `pacific-police-v1` in the browser). If its format changes, carry the old data over.
- Nova and the police run on the local LFM3 model. Facts come from the game, and the model only words them.
- The project stays proprietary, © Talmeez Ahmad. Check the licence of every model, texture and sound before using it.
