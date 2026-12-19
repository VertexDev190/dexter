# Changelog

## 0.12.0-beta — 2026-12-19

### The needle, the room and the slide box

- **Blood slides.** After the SHRED of someone from a case file, the next J takes a slide, before the bags. The slide box, with the name, sin and date, is in the HISTORY tab and in the phone app. Saved in `mods\dexter_slides.txt`. Innocents give no slide; one not taken before the job ends is lost.
- **M99 needle.** From behind an identified person, J puts them to sleep for 5 minutes; then into the car, to the room, and finished there, all with J. $400 in the market, the first one is free. The move into the room is checked and has three ways to get them out of a car (F3 uses it too).
- **Plastic in the room.** J at the room's point lays it; a SHRED on it leaves no blood and pays +$400.
- **K picks the identified person first** when they are within 25 m.
- **Rain washes the scene**, and a slide you did not take with it.
- **Bags thrown near the shore are found** later: news, suspicion, and in the end a name in the press.
- **Slide ranks** at 5, 10 and 20 slides: cash and a market discount.
- **Inner voice**, with a switch in SETTINGS.
- **Arrow keys in the phone app.** ↑/↓ pick a case, Enter tracks it or lets it go, → opens the slide box, ← goes back (box, files, the phone's home screen). The phone does not get these keys while the app is open. With a pad, A goes through the cases and the box one by one.
- **Crash while using the phone app:** the app's picture was replaced while the game could still be drawing the old one. Two pictures now take turns, and neither it nor the phone screen is touched until the game is done with it.
- One Enter in the phone app no longer counts twice (it skipped every other case when the game ran at 60 fps).
- **F3 (to the room) now works on someone who sits in a car.** Before, the game ignored the teleport and they stayed in the seat.
- The menu and the log show the right version (they still said 0.9.0-beta).

## 0.11.0-beta — 2026-12-16

### A DEXTER app in the phone, a GPS route, and blips that stay put

- **DEXTER app in the phone (with VISE).** A red-and-black **DEXTER tile** on the game phone's home screen. Pick it and the phone's own display shows the menu's case files tab: the Code rows (rule, suspicion, detective, blood), every open case with its sin, pay and distance, and the one you are tracking in red. Enter in the app tracks the next open case (after the last one, tracking stops); the arrow keys stay the phone's. Moving off the tile or closing the phone gives the display back. `[rules] phone_app=0` takes it out.
- **GPS route to the tracked case.** While a case is tracked, the satnav draws a route to it, follows the person when they move 40 m, and goes when you get within 35 m or stop tracking. `[rules] gps_route=0` turns it off.
- **DEXTER's messages show in the game's own hint box** (top left), so they are seen in full screen and with the HUD off. The next job step shows there too when it changes and every 45 s. `[rules] game_hints=0` turns it off.
- Hint box fix: the game takes the time in seconds, not milliseconds; the first message stayed up for hours and every later one waited behind it.
- **Works next to VISE.** Both hook the game's text lookup; with VISE loaded, DEXTER waits for VISE's hook and goes in front of it, so VISE's game UI and DEXTER's blip names both work.
- **Case blips fixed:** they were missing while only the detective's showed, some did not follow the person, some pointed at open sea, and there was one extra per blip. No more double markers (a script thread counts as ended only after 15 s unseen).
- Nobody on a boat or in the water becomes a case.
- **Crash fixed** when the script thread DEXTER works in ended during a long drive (the next thread had no script handler); threads without a handler are never used now, and DEXTER picks the script thread that has run longest.
- After a script thread ends a new one is always picked; before, map blips, kept case people and detective orders could stop for the rest of the session.
- **The game clock is read from the game's own clock**: no more entering the time in the menu.

## 0.10.1-beta — 2026-12-15

### Map blips and the detective fixed

- **Map blips are back.** Each open case file's person has a **named marker that follows them** (name, e.g. "Rosa Pruitt"); if the person cannot be found the marker sits on the search circle. The **detective shows as a red blip** that follows him. Turn them off with `[rules] map_blips=0`.
- **Why the detective walked away.** The detective's tasks (go to you / chase you), his mission-entity claim and the begging hands-up need a game script context. They now run on the game's script thread, in order, so the detective closes in instead of drifting off. Begging works for the same reason.
- **Case people stay put.** Case people are mission entities while the case is open, so the game no longer despawns them and the board stops churning. The file is dropped when you are 2 km from the person, or they die or vanish.
- **Invisible or see-through people** are never picked as a case or the detective.
- **Story people** (anyone a game script owns, e.g. the girlfriend who follows you at the start, or your relationship group) are never a case or the detective.
- After a guilty kill a new file comes in about 5 s.
- Emergency switches in the ini: `[debug] script_hook=0` (off), `[debug] text_hook=0` (blips stay unnamed), `[debug] entity_blip_state` (turns the detective blip off if the game ever dies on its first one).
- A stall watchdog writes to the log where DEXTER was if the game stops making frames.

## 0.10.0-beta — 2026-12-14

### The Code, stalking, blood, detective
- CASES tab: up to 3 case files on real peds (name, sin, reward, search circle on the map). Code rule: killing someone not on the board costs pay and suspicion.
- Stalking: 20 s at 12-45 m unseen identifies the file's ped (GUILTY label, +$300).
- Blood at the scene and in the trunk; clean it with J (4 s) or pay for it at the end of the job.
- Suspicion 0-100 (saved): full means a detective (a recruited driver or walker) tails the next job. Lose him at 200 m for 20 s, or get caught with evidence.
- K now picks the game's aim/interaction target first, then the ped in the middle of the screen, then the nearest.

### Begging, police look away (after PandaMart's findings)
- An identified case ped raises their hands when you come within 6 m (once per file).
- Market: Police look away, $2500, wanted ceiling 0 for 5 real minutes; not while wanted; the mod's own stars are held back too.
- HUD rows File and Heat; world labels for the suspect, blood and the detective.

## 0.9.0-beta — 2026-12-13

First public release.

### The loop
- Pick a target, bring it to your kill room, SHRED it into 4 bags and sink them in the lake.
- Carry, trunk and boat handling with one action key (J), with an on-screen hint for the next step.
- Time limit per job (default 10 min), optional night-only rule, game clock read from the game.

### Witnesses and police
- A witness must be within 20 m, alive, on your height level and facing you.
- Police from level 1, scaling with level: 1 star you can run from (40 m in 15 s), then one star per witness, then a longer search, then patrols.

### Levels and economy
- 10 levels (one per 3 slays) with new rules at levels 3, 5, 7, 9 and 10.
- Pay per job with clean, fast, witness and late modifiers, plus clean-streak multipliers.
- Random events (rain, rush client, special order, hot zone, quiet night).
- DEXTER MARKET: gear, weapon upgrades and supplies (bribe, extra time, cleaner, insurance).
- Records and a victim history (`mods\dexter_history.txt`).

### The Code, stalking, blood, detective
- CASES tab: up to 3 case files on real peds (name, sin, reward, search circle on the map). Code rule: killing someone not on the board costs pay and suspicion.
- Stalking: 20 s at 12-45 m unseen identifies the file's ped (GUILTY label, +$300).
- Blood at the scene and in the trunk; clean it with J (4 s) or pay for it at the end of the job.
- Suspicion 0-100 (saved): full means a detective (a recruited driver or walker) tails the next job. Lose him at 200 m for 20 s, or get caught with evidence.
- K now picks the ped in the middle of the screen, then the nearest.
- HUD rows File and Heat; world labels for the suspect, blood and the detective.

### Interface
- In-game menu (7 tabs) and HUD, drawn as an overlay.
- English and Turkish: switch in SETTINGS > DİL / LANGUAGE or with `lang=` in `dexter.ini`. The first start picks the Windows UI language. The menu width follows the longer texts.
- All keys configurable in `dexter.ini`.

### Known limitations
- Supports game build 1.0.2.1 only.
- The overlay needs windowed or borderless mode.
- See README for the full list.
