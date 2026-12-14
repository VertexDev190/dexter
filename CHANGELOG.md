# Changelog

## 0.10.0-beta — unreleased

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
