# 215 — Split screen: starting it, and coming back

Part of: 198 · Agent: Sonnet · Branch: ow/215-panes-start · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Context
Codex wrote most of ticket 198 and was cut off before testing. src/start_screen.c has a PLAYERS row, src/ow_input.c has `OwInputDevices`, `OwInputStart`, `OwInputDisconnect`,
`OwInputConnect`.

## Files
src/start_screen.c, src/ow_input.c, src/ow_zones.c, src/main.c, README.md, tests

## Steps
1. Read `git show ow/198-split-screen-ui -- src/start_screen.c src/ow_input.c src/main.c`. Check each promise in the README section "Local open-world co-op" against the code. List
   what holds and what does not.
2. Move the pure part of `OwInputDevices` (how many controllers, how many players: who gets what) into src/ow_pad.c or a header without SDL, and unit-test it: 1-4 players with 0-4
   controllers. One too few: player 1 has mouse and keyboard. Two or more too few: refused, with a line on the start screen.
3. Players 2-4 in a world that never had them start beside player 1. Players who were there before start at their saved place. See `RestorePlayers` in src/ow_zones.c: a record with
   `zone == 0` is somebody who was never there.
4. A world saved with 3 players must load with 1, 2 and 4, and nobody's things are lost: the records of the absent stay in the file (`OwZonesExport`).
5. Fix what you find. Keep `--open-world SEED --simultaneous-coop N` working.

## Accept
- [ ] The unit test for the devices.
- [ ] Runs that save with 3 players (let it run past an autosave, see src/ow_saveio.c), then load the same folder with 1, 2 and 4. runs.sh moves the old save away unless `KEEP=1`
      is set. Say where each player stands and what they carry (SMW_OW_CONSOLE `give` before saving).
- [ ] Self-check run with 3 players.
