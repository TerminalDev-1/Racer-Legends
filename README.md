# Racer Legends

An open-world driving game starting in Kingston upon Thames, with flights to Lahore, Mumbai and New York. Drive, walk, work shifts, rob the jeweler, do your time and talk to the car. Speech recognition and the in-game assistant run entirely on your own computer.

Built with three.js, [Whisper](https://github.com/openai/whisper) (through faster-whisper) and [LFM3 1.7B](https://huggingface.co/LiquidAI/LFM3-1.7B-GGUF) (through node-llama-cpp).

> **Not open source.** Copyright © 2026 Talmeez Ahmad, all rights reserved. Nobody may use, run, copy, change or redistribute this project without written permission. See [LICENSE](LICENSE).

## Start

On Windows, launch **Play Racer Legends.cmd**. The first start installs the packages and the voice model.

For a manual setup you need Node 24 and Python 3.12 or newer:

```
npm ci
"Voice setup.cmd"
npm run model
npm run dev -- --host 127.0.0.1 --port 5182
```

`npm run voice` downloads Kokoro-82M (the full-precision ONNX model, 326 MB) from Hugging Face into `data/models/kokoro`; the launcher runs it on the first start. The full-precision model is used because on a laptop CPU it speaks about three times as fast as the 92 MB quantised one.

`npm run model` is optional. It downloads and verifies the official LFM3 1.7B GGUF (1.05 GB) from Liquid AI, which runs Ara, the police officers and dispatch on the CPU. The very first start reads each character's instructions once, which takes about a minute in the background. Later starts take about four. Without the model, direct commands still work and the police follow a script. Voice and Ara need the local Vite server, so a static `dist` folder has neither.

## Controls

| Key | Action |
| --- | --- |
| W or ↑ | Drive forward. On foot you run by yourself outdoors, and walk indoors |
| S or ↓ | Brake, then reverse when you keep holding or press again. On foot, walk backwards |
| A / D or ← / → | Steer. On foot they turn the camera for as long as you hold them |
| Space | On foot, jump. With a gun, shoot |
| E | Get out or back in |
| F | Exit the car, enter a building, work at the counter, use things at home. On the street: talk to whoever is next to you, or break into a stopped car |
| Q | On foot, throw a punch |
| X | Rob the register, smash a display case, post bail |
| Q / Z | On duty: siren, next target (no punching on duty) |
| 1 – 5 | On duty, with a driver: licence, ticket, court, warning, arrest |
| G | Phone |
| N | Ara |
| V | First or third person |
| T / Y | Change time / weather |
| 1 – 9, ↑ / ↓, Enter | On a ring: choose an event. R starts it over, Backspace leaves |
| H | How to play, and the voice commands |

## Weather

Weather runs in a fixed cycle: sunny, cloudy, rain, storm, fog, and cloudy again. Press **Y**, or ask for what you want: "make it rain", "thunderstorm".

Rain and storms have sound, made as you play rather than from recordings. Rain is a bed of drops that gets heavier with the weather, with a closer patter on the roof when you sit in the car. Storms add wind in gusts and lightning, and the thunder comes as late as its distance says: a crack when the strike is close, a long low rumble when it is far away. It gets quieter indoors and while someone talks. `rain.js` draws the rain and `storm.js` makes the sound.

## Travel

Say “take me to the airport” to Ara, type it in chat, or choose **Airport** in the phone's Maps directory. Kingston’s Terminal 1 sits in town now, on Terminal Way just east of the starting street, with Airport Hotel beside it. Blue ✈ signs point the way from the high street. The M25 leads to Hounslow. Other cities still have their original motorway terminals.

1. At Terminal 1 press **F** to get out. Walk straight through Departures to desk 01.
2. Press **F** to buy a one-way ticket. Each costs 50 in the local currency. A police response blocks purchases and boarding.
3. Follow the yellow lines to Gate A1 and press **F** to board. After landing, walk out through Arrivals and press **E** for your car. Return flights work the same way.

Each city is a stylised game map built around the same street grid. Regional streetscapes, landmarks, weather, motorway bends and driving sides vary. New York drives on the right. The other three cities drive on the left. You keep the same car and wallet balance across cities, with prices in local units and no exchange rates. Your destination and any unspent boarding pass are saved with your career. Landing reloads the game to load one city at a time.

## Voice

Turn on **Voice** and talk normally: "get out", "turn right, then speed up to 60", "take me to the marina". Whisper `base.en` transcribes each sentence on the CPU. Driving commands act at once and everything else goes to Ara. Audio never leaves the computer.

## The river

Drive at the railing at 15 mph or more, as straight as you like, and the car goes through it. What follows is a short film (skip it with **Space**): the car drops into the water, sinks, and folds out a hull, two side floats and water jets. When it comes up you are driving a boat.

- W is the throttle and S goes astern. Faster cars make faster boats.
- Slipways on both banks take you back ashore, and you can drive down one to launch without breaking anything. Bridges cross the river, and there is room between the piers.
- Going through the railing costs £80 and brings two police boats, every time. Stop next to them and you are arrested.
- They shout for six seconds, then shoot. Rounds go where you would be if you kept going straight, so weaving makes them miss. Past 48 m they hold their fire, and alongside you they try to board instead. Every hit costs hull, and at nothing left the engine is gone.
- Their engines only take about 25 seconds flat out. Get 140 m ahead and they lose you. Come up a slipway before that and the cars on land take over.

`voyage.js` holds the rules of the dive and the boat, `marine.js` the police boats, `gunfire.js` the shooting, and `fleet.js` draws it.

## Ara

Ara is the co-pilot. Ask for a place or a job and the car drives there by itself, with the phone closed. The **Ara** button at the top right (or **N**) opens the chat. During every trip Ara announces the distance and arrival time, checks the job board, counts down the last stretch and speaks up when the police get involved. Say "take that job" to accept the latest find.

Ara also speaks up on her own. When nothing else is going on she brings up something that fits the moment about every 45 seconds, and every 15 to 20 at the wheel: an open shift, a sunset by the water, the way home at night, a fresh payday. Most messages come with a button, and answering "yes" does the same. While you drive, also on a trip, every other message is a question. Just answer it, by voice or in the chat, and she picks it up from there. She stays quiet during police stops and robberies.

Everybody who talks has a human voice from **Kokoro**, an 82M-parameter neural speech model that runs offline on the CPU inside the dev server. Ara, Officer Reyes, dispatch, the judge, the news anchors and the people on the street each get their own British or American voice, and every stranger keeps the same voice each time you meet them. Every line is levelled to the same loudness, with a limiter on the peaks, so voices sit clearly over the engine, the sirens and the rain. A line is made sentence by sentence, so the first words play while the rest are still being made: a new line starts in under two seconds, and anything said before comes back at once from `data/voices`. Without Kokoro, or if it fails, the browser's voices take over: the neural "Natural" voices wherever the browser has them (Edge has them built in, Chrome has Google's), else the old desktop voices, matched to whether the speaker is a man or a woman.

Replies stream in word by word as the model writes them, and the chat shows the measured speed. Driving commands and distance updates are fixed lines, so they are instant.

Facts about trips, jobs, money, police and weather come straight from the game state, and LFM3 puts them into words. A reply with a number or place that is not in those facts is thrown away. LFM3 also handles loose phrasing, requests with several parts ("make it foggy and head to Old Town") and small talk. It acts by calling tools: drive to a place, find or take a job, change the sky, set a speed or operate the car. Calls are checked before they run. Small talk can still contain mistakes.

The police work the same way. Rules in `interview.js` decide the questions, what counts as a lie and how a talk ends, so nothing depends on chance. LFM3 writes the reactions and picks between the outcomes that are fair, and a scripted line steps in when its answer does not fit.

## Clock Court and collisions

Choose **Big Ben** in Kingston Maps for the clock tower near High Street. Its four dials are modelled in full, with raised numerals and moving hands that tick over with every minute of the game clock. After dark the opal glass and the lantern above the belfry are lit.

Every car is solid, yours included. A crash is judged by how hard the two bodies meet:

- **Damage.** Bodywork crumples where it was hit, on your car and on theirs. Paint scrapes off, glass cracks, lamps break, parts and skid marks stay on the road.
- **Condition.** The diagram beside the speedometer measures the real bodywork: each of its eight panels colours in by how far that part of the car is pushed in, and the number is the condition left, where 100% is a perfect car. Another hit never makes it go up. A damaged car is slower and pulls to one side, and smokes when its front is wrecked. Damage is saved with your career.
- **Repair.** Stop at the **Garage** for a moment, with no police around, and pay for what is broken.
- **Police.** Hitting another car at about 11 mph or more, any police car at all, or a wall at about 22 mph is always reported. It costs £40, or £80 for a police car, and a patrol comes to the scene. The crash is marked on the phone's map. Officers ask whether you are hurt and what happened, and check your answers against the crash.
- **People.** From a closing speed of about 11 mph the other driver gets out. Somebody who is fine looks at the damage, has words with you, films it and makes phone calls. From about 22 mph they are hurt and lean against their car, holding their ribs. Passers-by stop and film. A second officer gives first aid until the ambulance arrives, and traffic lets it through. Two paramedics check a shaken driver on the spot, who then drives on. Somebody who is hurt is walked into the ambulance and taken to hospital. After a hard crash a paramedic checks on you too. `rescue.js` holds the rules and `ambulance.js` draws them.
- **Stay there.** Drive more than 60 m away and it becomes a hit and run: another £60 and a pursuit.

Reverse to clear a blocked lane. GPS waits for space and resumes the route.

## Police

- Look for officers with handheld speed meters beside parked estates. Passing a check over the limit triggers a response immediately, even before the usual four-second grace period. The officer runs back to the car and follows you. Returning drivers with a record go straight into pursuit.

- Every road has its own speed limit, on signs after each junction and next to your speed: 70 mph on the motorway, 60 on country roads, 50 on northern avenues, 40 by the waterfront, 30 on the other avenues, cross streets and airport approach, and 20 in City Center, Old Town and the house neighbourhoods. Saying "drive" follows the signs.
- At or under the limit nobody stops you. Over it, Ara warns you, and after four seconds it costs £25, or £60 from 30 mph over, and a patrol car pulls you over on a first offence. Your record survives a reload. On a new speeding run or robbery alarm, a patrol within 58 metres recognises a repeat offender and starts pursuit immediately. Ordinary alarm dispatch still runs if no patrol is close. The existing car and foot escape distances still apply. Where the limit drops you get a few extra seconds to slow down.
- Pull over and Officer Reyes walks to your window and questions you. Answer by voice, by typing or with a button. A stop is several questions long, and Reyes remembers everything you said.
- Answers are checked against the game: your speed, your GPS destination, your job and your record. Dodge a question and it gets asked again. Get caught lying and Reyes tells you how they know.
- Every insult gets a reaction and more questions. The second one is the last warning, and the third means handcuffs. A threat skips straight to that. Swearing at nobody in particular only earns a remark unless you keep it up, and an apology takes one strike back.
- Reyes listens to how you say it. Panic ("I got scared"), honest mistakes ("I didn't see the sign") and careful guesses are believed and met with kindness, and a lie can be taken back. Clear words are recognised by rules, and LFM3 judges the tone of everything else. Its verdict can only count in your favour.
- An honest mistake up to 30 mph over gets the fine cancelled. Stopping late because you panicked is not treated as a getaway, as long as it was under 45 seconds, in the car, and you are straight about it.
- Polite, honest drivers leave with a warning at most. Rude or lying ones get an extra £30 ticket.
- Keep driving and it becomes a pursuit with a second cruiser. Dispatch picks between a spike strip, a roadblock, ramming and boxing you in. It remembers what worked on you, also after a restart, and drops tactics that keep failing.
- Change lanes to miss the spikes, or take the gap beside a roadblock. Get out of the car and the officers chase you on foot. Hiding in a shop for about 15 seconds shakes them off.
- Cruisers drive like cars, not like beads on your trail. One that ends up in front of you does not copy your turn: it brakes, swings round and picks the trail back up behind you. A cruiser stuck behind traffic pulls out and goes round.
- **Ram them.** A hard hit (about 27 mph closing speed) or a few lighter knocks wrecks a cruiser. It stays where it stopped, dented. Both officers get out and run after you on foot. If you are too fast they give up, radio for backup and wait. The next unit stops beside them, they get in, and it rejoins the chase. If you stop near officers on foot, they walk up to your door and arrest you. `rammed()`, `disable()`, `strand()` and `board()` in `patrol.js` hold the rules.
- Getting caught costs another £45. After a long chase (about half a minute, or any running on foot) you are questioned and then arrested, with short panic as the only exception.
- Under arrest you are handcuffed, read your rights, walked around the traffic to the cruiser, put in the back seat and questioned again in the interrogation room. V switches between your chair and the security camera. Lies, insults and showing no remorse go on the bill, up to £150, and add nights in jail. Owning up and cooperating keeps it short, and asking for a lawyer ends the interview.
- Every offence also goes on your record until a court has dealt with it. Paying the fine on the spot does not remove it. Once the list is long enough (eight speeding tickets, or a robbery and two smaller things), the next officer who looks you up arrests you, however polite you are.
- Red lights and stop signs count too. Running a red light costs £40, rolling through a stop sign £30 and staying on the wrong side of the road £40, and a patrol comes for it. Junctions with stop signs have no lights: come to a full stop at the line, then go. The sign for what is ahead shows next to your speed. Ara and the rest of the traffic obey them as well.
- Tickets lead to court. Two game hours after the first one you are due at a hearing, and the button at the top tells you when. See below.
- The morning after the interrogation you stand trial. See below.
- After a prison sentence you go to a cell. The clock at the top shows jail time, at two seconds per hour. Walk around, sleep on the bunk with **F** to skip to the next morning, or post bail with **X** for £60 per night left. Then you are back next to your car.
- Stay more than 170 m ahead and they lose you.
- Sirens, radio chatter, doors, footsteps and impacts come from where they happen, and get quieter while someone talks or the microphone listens.
- The siren is built like an electronic one: a horn-filtered square tone that wails from far off and yelps, then pierces, up close, with a light street echo.

## People

Everybody walks, runs and sprints on the same gait cycles (`locomotion.js`), taken from the joint angles of real gait. The heel lands with the toes up, the knee gives as the weight comes on, the heel lifts and the toes push off, and the knee folds to carry the foot through. Runners spend part of every step in the air. The pelvis twists and drops with each step, the chest turns against it and the head stays level. Starting, stopping and changing pace blend over a moment instead of snapping. Standing people shift their weight from one leg to the other and breathe.

**Space** jumps on foot: about 55 cm up, legs tucked, arms out, and the knees take the landing.

## On the street

- **Talk.** Walk up to somebody and press **F**. They stop, turn to you and say something that fits: the weather, the hour, the life you are playing, whether the police are after you, and whether you have just hit somebody. Stop the same person again and they remember. Lines are in `street.js`.
- **People come to you.** Every minute or two on foot, somebody walking past has a reason to stop: they are lost and ask the way to a shop, like your jacket, saw your car earlier, want the time or a couple of quid for the bus, are doing a survey, or, when you are wanted, warn you the police are asking about you. They walk over, stop in front of you and say it, and the camera turns side on so you see both faces. Talking to somebody with **F** starts the same kind of conversation.
- **A real conversation.** Answer by voice, by typing or with a button, even while they are still talking. LFM3 answers as that person, with a name, a job and a mood that stay the same every time you meet them, in about a second and a half, and each of them has their own Kokoro voice. Say goodbye, insult them or walk off and they leave and walk back to their route. Without LFM3 they answer from written lines that listen for the gist. Nobody stops for a chat while the police are on to you, and Ara keeps quiet until it is over.
- **Punch.** **Q** throws a right hand. Whoever is in front goes over backwards, lies there a moment, sits up, gets back on their feet and runs. Anybody watching gets nervous, and unless you are already wanted it is reported as assault, with a fine.
- **Take a car.** Next to an ordinary car that has stopped, **F** breaks the window and opens the door, and you drive off in it, in its own body and paint. Your own cars wait in the garage (Cars on the phone). The owner calls the police, so expect to be pulled over. Police cars and the ones they are chasing cannot be taken, and on duty you take nothing.

Up close a person is drawn in full by `pedestrian.js`, out to 18 m and up to ten at a time. Everyone has a sculpted face, one of several builds, hair or a headscarf, clothes with folds and seams, and an umbrella when it rains (`fabric.js`, `umbrella.js`). Further off they are drawn in batches by `crowd.js`, on the same cycles and in the smooth cut of their shapes, with only hands and shoes in the lightest one.

## Loading

A white panel with moving chevrons sits over the game while it loads. When you switch lives, a blurred last picture of the city stays behind it. Every shader the first frames need, shadows and reflections included, is compiled at once on the graphics driver's own threads (`warmup.js`) instead of one after another inside the first frame, which about halves the wait.

## Five lives

The game starts at a tray with five lives to pick from. Behind it is the real city, with a scene for each life: the funfair, the docks at night, the police station, the bus station, and a street outside the stadium with two cruisers. **↑**, **↓** or **1 – 5** picks one and **Enter** starts it; with the mouse, the first click shows a life and the second starts it. You can switch later from the pause screen (**P**). Each life has its own wallet, cars, police record, medals and dents.

`menu.js` is the tray and `lobby.js` sets the scenes. The scenes borrow the headlight of your own car, because a new light would make every shader compile again.

**Reset progress**, at the bottom right, wipes every life back to a fresh start: wallets, cars, dents, warrants, court dates, news and messages. Press it twice (or **Delete** twice) within four seconds; the first press turns it red and asks again. `wipe()` in `mode.js` clears every `racer-` and `pacific-` key except the chosen life.

**Civilian** is the life described in the rest of this file.

**City Chase** is a survival mode. There is no job, no fines and no court:
- **Empty streets.** No pedestrians, no civilian traffic and no ambulances. The only cars on the road are police.
- **Every car is yours.** You start in the Legend R1, a petrol supercar you can hear, and **C** swaps to any car in the showroom. Dents show, but they never slow you down, and every run starts with the car repaired.
- You get an eight-second head start. Then every cop in the city comes for you.
- **Police motorcycles.** Every other unit after the first car is a bike: quicker than the cars, but one knock (about 11 mph) puts it on its side. The rider gets up and keeps chasing on foot, helmet still on. Bikes never stop to pick up stranded officers, so a car is sent when somebody is waiting. `motorbike.js` draws them.
- **Heat** goes up a star every 35 seconds you are chased, up to six. Each star adds a unit (from two up to seven) and about 10 mph to their top speed. They can also keep up with a share of your speed: 82% at one star, up to 95% at six. A faster car always pulls away, but at high heat it takes good driving, not just a long straight.
- **Fair, not easy.** Cruisers never run into the back of you on purpose, and a wreck costs them a car until backup arrives. Lose them (170 m) and you get an 18-second breather at the same heat.
- **Busted** ends the run. Nobody arrests you: the bar at the top shows how long you lasted, and after six seconds a new run starts on clear streets.
- **Help on the way.** Five places in the South Quarter are lit for you: new bodywork at the scrapyard, a jammer that stops the cruisers, new plates that cost the police a star, race fuel, and a crowd at the funfair to vanish in. Each one needs a while before it works again.
- The menu shows your best time and how many runs you have played. `citychase.js` holds the rules, and they are saved under `pacific-chase-v1`, so **Reset progress** clears them too.

**Criminal** puts you in a black mask with no face:

- **Every police car knows you.** The moment you pass one, moving or parked, it turns around and comes after you with two more. Nobody asks you to pull over and nobody writes tickets.
- **They chase further.** You have to get 230 m away instead of 170 m. On foot it is 45 m. If they catch you, it is handcuffs, the interrogation room and court.
- **Rob the bar.** There is one in every part of town. The till is worth the most, and every guest has a wallet. **F** robs, in any shop.
- **Break into flats.** Walk up to a block of flats and press **F**. The lock takes three seconds and always opens. Inside are six things worth taking, up to a safe with 900 in it. The neighbours always call the police, who set off 55 seconds later.
- **Scores** on your phone lists what is worth robbing, how much is in it and how far it is.

The bag only becomes your money once the police have lost you.

A stranger texts you with a way out of the country. Once your brother has given you a new passport and a pistol, a car is waiting for you at the kerb with its engine running. The local police have traced you, so get in: they come after you by car, and lose you like any other chase. They only shoot if you fire first.

**Police** puts you in uniform, in a marked car with blue lights:

- **The map.** The panel at the top right shows the city in 3D, turned the way you are driving. An amber arrow is somebody speeding, with their speed. A red one is wanted. The same arrows float over their cars in the street, and those off the map wait at its edge and point the way. **Z** picks the next one, and the card below the map gives the reason, the distance and the direction.
- **Easy to spot.** Everybody who is wanted or running glows red, through traffic and walls, with a beam of light over them that shows from streets away. A tag says who it is and how far. When they are out of the picture it waits at the edge of the screen and points the way.
- **The road is yours.** With the siren on, or with somebody running from you, traffic on both sides pulls over well before you get there, junctions wait and people step back from the kerb. You cannot crash: the car steers and brakes by itself before it would hit anything. Only the one you are chasing can be rammed, and that does not hurt your car.
- **Pull them over.** Get behind a car and turn on the siren with **Q**. Most people stop at the kerb. You can stop anybody in traffic this way, also without a reason.
- **Chase them.** Every third speeder runs, and everybody who is wanted does. Stay close with the siren on, push them or box them in, and the bar under the card fills up. When it is full they give up, every time. Fall back and it drains. Get too far behind and they are gone.
- **Talk to the driver.** Get out with **F** and walk up. Check the licence, then write a ticket, send them to court, let them off with a warning or arrest them. Each decision is judged on the facts: how far over the limit they were, whether they ran, and what the computer says about them. Good calls pay. Bad ones get you a complaint.
- **Make arrests.** Wanted drivers jump out and run when you stop them. They are fast at first and get tired. Hold **W** and you sprint after them at 9 m/s, **F** for the handcuffs, then walk them to your car.

`beat.js` holds the rules of a shift, `duty.js` puts it on the screen, `clearway.js` keeps the road clear and the car in one piece, `spotlight.js` marks the suspects, `minimap.js` draws the map and `patrolcar.js` is the car.

**Anthropic** is the civilian life with the [easter eggs](#easter-eggs) turned all the way up:

- **Faces removed for safety.** Everybody on the pavement is a blank cream mannequin with no face at all, and so are you.
- **Everybody has an opinion.** The four people nearest you each carry a speech bubble about it, swearing included. A person always says the same thing, and bubbles that would cover each other stack instead.
- **Billboards everywhere.** Every fourth block near the middle of town has a roast on its roof, three different ones between them.
- **Ara will not shut up.** She goes off about Anthropic by herself every 50 seconds, without being asked.
- **Your phone blows up.** Texts arrive every 18 to 32 seconds instead of every minute or two.
- **The news runs nothing else.** RLN covers the city waking up with no faces, and Google's agents running their own experiments.

`placards.js` draws the bubbles, the faceless look is in `wardrobe.js` and `people.js`, and `mode.js` says which life is running.

## In court

Crown Court is a real building on the map. You get there in handcuffs, or you walk in yourself and choose “Face your charges”.

1. The clerk reads up to four counts, taken from what you actually did. Plead guilty or not guilty to each, with a button, by typing or out loud. Pleading guilty takes a third off.
2. If you fight a count, the prosecutor presents the evidence. Every piece of evidence has exactly one hole in it. Pick the argument that points at it and the jury clears you on that count. Anything else does not work.
3. You get the last word. An apology takes a night off, insulting the judge adds two.
4. The foreman reads the verdicts and the judge passes sentence: free to go, a fine, or up to seven nights in prison. What you said in the interrogation room counts too.

### Traffic court

Speeding, red lights, stop signs and driving on the wrong side end up here as well. You are told when to appear and have two hours to walk in and choose “Face your charges”. A judge hears the case without a jury or handcuffs, and nobody goes to prison for it. Win, and the fines you already paid for it come back. Lose, and you pay a court fine. If you do not turn up, a warrant goes out and any police car that sees you arrests you.

**Space** moves to the next line. `rules.js` watches the road, `summons.js` keeps the appointments, `docket.js` keeps the record, `trial.js` holds the rules, `hearing.js` runs the session and `courtroom.js` draws it.

## The news

RLN News has its own building with a big screen on the front, and you can walk in and stand behind the cameras in Studio 1. There is one programme, and it is the same everywhere: on the building, on the TV at home and in the **News** app on your phone.

- Every story is something that happened: a robbery, a chase, a crash, a verdict, a thunderstorm. The pictures are taken in the game at that moment, or from the air.
- While the police are chasing you, on the road, on foot or on the river, the news goes live. A helicopter circles above you and a reporter talks over the pictures. Press **G** and open News to watch yourself while you drive.
- Two presenters read the stories out loud, and the weather comes around too.

`newsroom.js` decides what is on air, `studio.js` is the studio and `broadcast.js` mixes the picture.

## Robbery

- Press **X** at any counter, or say "this is a robbery", to empty the register. Each shop holds a fixed amount.
- **Crown Jewelers** has four display cases with £350 each. There is one across the street from home and more all over the city.
- The first broken case starts one 60-second countdown to police dispatch. Additional cases do not restart it. Registers give you 30 seconds. After clearing all four cases or emptying the till, you break into a sprint for the door and on to your car by yourself. Press a movement key to take over, and **E** to sprint for the car again.
- The money is yours once the police lose you. Get caught and it is gone, the questions are about the robbery and you go to jail. Staying inside does not help: officers come in after a few seconds.
- A robbed shop needs five minutes before there is anything to take again, and nobody there will hire you until then.

## The east side

Kingston is twice as wide as it used to be. The motorway junction moved 720 metres east, and a new half of town fills the gap:

- **Terminal Way** runs past Terminal 1, the Apple Store and the Microsoft Store.
- **Eden Walk** and a second cluster of towers sit to the north.
- The **Kingston Eye** is a 66-metre observation wheel in a plaza on the north-east side. Its 24 pods stay level as it turns, and it lights up at night.
- **Eastside Park** has the lawns beside the Eye.
- There are two house neighbourhoods. **Elmwood** has family houses with gardens, south of the airport. **Coombe Hill** has big detached houses up north.

## Home

In Kingston you start with a house: **162 Eden Street** in Elmwood. Bayview Apartments is gone there. Say "take me home" or pick Home on the phone. Inside you can sleep until eight in the morning, change your jacket at the wardrobe and watch TV. The back windows look over the garden, and the view follows the time of day. Other cities still have Apartment 12B in Bayview Apartments.

### Buying a house

Open **Homes** on the phone. It lists every house for sale with its street, neighbourhood, bedrooms and price. Elmwood houses start at £800 and Coombe Hill houses at £2,800. Houses for sale have a FOR SALE board on the lawn. Buy one and the car drives you straight there. You can own several houses and move between them from the Homes app. The house you live in is where "take me home" goes.

## Computers

The **Apple Store** sells the MacBook Air, MacBook Pro and iMac. Across the road, the **Microsoft Store** sells the Surface Pro, Surface Laptop and a Windows gaming PC. Walk up to a table and press **F** to see a machine and buy it. It is delivered to the desk in your house.

At home, walk to the desk and press **F** to switch the computer on. A Mac boots into a menu bar and dock. A Windows machine boots into a taskbar and Start menu. Both have:

- a **browser** with an address bar. It has built-in pages for Kingston Homes, RLN News and City Bank. Real sites such as Wikipedia and OpenStreetMap open inside it where the site allows that, and every page has a link to open it in a real tab.
- **Notes**, which are saved in the browser.
- **Homes**, **News** and **Bank** shortcuts.

**Esc** shuts the computer down.

## The South Quarter

South of the old streets every city has a new quarter, with eleven places that go by their local names (`network.js`): a race circuit with grandstands, docks, a night market, a bus station, a hospital, a police station, a fire station, a scrapyard, a stadium, a funfair with a big wheel, and a rollercoaster you can ride. `quarter.js` builds the quarter and `speedway.js` the circuit.

## Events

Rings on the road, and dots on the map, mark a place with something to do. Stop on one and press **F** for the list, or open **Events** on the phone, which shows your medals and how far everything is, and drives you there.

- **Every life has its own.** The same docks are a crate-smashing yard for a civilian, a cargo pickup for a criminal, a skills pan for the police and a GPU run in Anthropic.
- **Kinds.** Races against drivers with names, laps against the clock, taxi fares, deliveries, cones, crates, cars stolen to order, blue-light runs, a strongman and the rollercoaster.
- **Medals.** Gold, silver or bronze. The times come from the route and the car you are driving, so a slower car gets longer. A medal pays in full once and less after that.
- Nothing that matters is left to chance: a medal only depends on how you drove.

`events.js` holds the catalogue and the rules, `activities.js` puts them on the screen. Medals are saved under `racer-events-v1`.

## The screen

Everything on the screen looks like moulded white plastic, like the switches in a car. Panels are thick slabs with a side you can see, buttons are keys that go down when you press them, maps and text fields are sunk into the panel they belong to, and money is on a yellow number plate. The main button takes its colour from the country you are in. None of it blurs the game behind it, which would cost frames. Money, place and time are at the top left, a street map that turns with you is at the bottom left with the name of the street under it (`chart.js`), and the speed, the limit and any damage are at the bottom right. `shell.css` holds the colours and the materials, `hud.css` the driving screen, `events.css` the events board, races and results, `menu.css` the menu and `phone.css` the phone.

In a window narrower than about 1020 pixels the controls get the bottom to themselves, the map and the dial stand on them, and messages hang under each other at the top. `fit.js` measures whatever changes size, so nothing lands on top of anything else.

## Jobs

Pick a shift in Jobs or ask Ara. Go in with **F**, walk to the counter and match three customer requests to get paid. Wallet keeps your balance and history in the browser.

## Easter eggs

In December 2026 Anthropic announced it would block LLM pretraining research in Claude, starting with its next Opus model. The game has opinions about that.

- **Ara.** Mention Anthropic, Claude, Opus, Fable or Mythos in the chat or by voice and she goes off about it, swearing like she means it. Every third reply is a straight opinion from a Claude model. She never repeats herself until she has said everything.
- **Texts.** Four seconds into every game somebody from town texts you about it, and someone else every minute or two after that: Jaz, Big Mo, Priya, Deano, Aunty Nasreen and the rest, and now and then Claude itself. A banner slides in at the top of the screen. Tap it, or open Texts on the phone, which now has an inbox with a conversation per contact. Answer with a button and they answer back.
- **The billboard.** On the roof of the corner building across the first junction from where you start, angled at you. It is lit from inside, so it shows at night too.
- **RLN News.** Two tech stories fill the quiet hours, on the building, at home and in the News app.

The facts in the lines come from Anthropic's post "Expanding our safeguards on AI research" (18 December 2026) and its 8 December usage policy change on cryptanalysis. `roast.js` holds Ara's lines and the news, `gossip.js` the contacts and their texts, and `billboard.js` draws the sign.

Flicker between close surfaces (the clock faces, house paths and drives) is avoided by spacing layers a few centimetres apart, giving thin overlays a polygon offset, and pushing the camera's near plane out to 0.35 m in the chase view and 0.2 m on foot. It only comes back to 0.09 m in the cabin and first person, where things really are that close.

## Development

`npm test` runs the test suite. The people are sculpted in code: `npm run people` builds `public/people.bin` from the shapes in `tools/sculpt`. `tests/speech/speech-check.html` on the dev server plays synthetic voice samples through the real audio pipeline. In development, `tests/helpers.js` starts any event from the console and drives it.

## The desktop version

`native/` holds a translation of the game into C++ without any graphics library. Everything in the browser version is in it: the menu, all five lives, traffic, the police and City Chase, people on the pavements, and a city you can walk around in. Ara is there too: she drives you to every place on the map, takes orders in plain words and chats with the same language model and voice. Press B to talk to her. Shops, pubs, the car showroom and your home are open, so you can work, buy cars and sleep. The police walk to your window, question you, and take you to court and to jail. Races and paid jobs start from rings in the street, and every till can be robbed. You can leave the country by plane ticket or with a smuggler, answer texts, and watch RLN News cover it all. Crash and an ambulance comes. On duty you pull people over, talk to them at the roadside and chase them on foot. Drive through the railing and the car becomes a boat, with armed river police after it, and the open sea leads to the other countries. The computer on your desk has a browser that shows real web pages, and houses are for sale on it and on the phone. [native/README.md](native/README.md) says how to build it, how fast it is and what is different.

## License

Copyright © 2026 Talmeez Ahmad. All rights reserved. This is proprietary software, published for viewing only. You may not use, run, copy, modify or distribute it without written permission. The full terms are in [LICENSE](LICENSE). Components by others keep their own licenses, listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
