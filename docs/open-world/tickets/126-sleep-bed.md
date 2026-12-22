# 126 — Sleeping in a bed skips the night

Phase: villages · Depends on: 110, 114 · Branch: ow/126-sleep-bed (from ow/int-1222) · Status: done · Owner: Qwen

`VILLAGES.md` §2 and §7: sleeping in a bed skips to dawn and sets your respawn. Default V5: online, every player in
the zone must be in bed.

## Today
- **Clock.** The day/night clock is `g_ow.clock` (saved and hashed). `OwIsNight` and `OwDayPhase` are in
  `src/ow_mode.c` / `ow_mode.h`. Read how `SMW_OW_CLOCK` sets it.
- **Beds.** Village houses (110, `src/ow_village.c`) have furniture tiles. Find the bed tile (or the furniture list
  `OwVillageAt` uses).
- **Claims and respawn.** 114's claim and home respawn are in `src/ow_mode.c` (search `claim`).

## Steps
1. **Sleeping.** A player standing on or next to a bed tile at night who presses Up goes to sleep. Add a per-player
   `sleeping` flag to the player state that's saved and hashed, next to the other per-player fields 114 added.
   - While sleeping, the player's input is ignored. Any button press wakes them.
2. **Skipping the night.** When **every** player in the zone is sleeping, set `g_ow.clock` to dawn (the first value
   where `OwIsNight` is false; find the value from `OwDayPhase`), and wake everyone. Offline with one player, that
   means at once.
3. **Respawn.** Sleeping in a bed inside your claimed house (114) changes nothing more: your respawn is already
   there. Sleeping in any other bed leaves your respawn as it is.
4. **Script.** Add `SMW_OW_SCRIPT=24`: walk to a bed in a village (`SMW_OW_FINDVILLAGE=1`, with `SMW_OW_CLOCK` set
   to night), press Up, and print the clock before and after.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] The script-24 log shows the clock jumping from night to dawn.
- [ ] A frame after waking shows daylight (no night tint). Viewed, never committed.
- [ ] Self-check during the script: 0 mismatches.

## Done and review (Qwen via the runner, Claude review, 2026-12-22)
88c28da: `g_ow.sleeping[4]` (snapshot and hash, not saved: a sleep never outlasts a session), `OwAtBed`, and script
24. **Accept.**
- **Script 24:** "clock 25031 (night 1) -> 36000 (dawn)". Self-checks at frames 360 and 720: 0 mismatches.
- **My frame (400):** daylight in the village house, with Mario next to the bed.
- Merged into `ow/int-1222` (4f51f85), together with 124 (d6f70d6, its script renumbered to 23). `make test`
  passes, scripts 17 and 23 both work, and the build is installed (d6f70d6).
