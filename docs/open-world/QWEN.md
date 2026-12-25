# Small tickets 213-246 (2026-12-25)

The Codex tickets 198-207 cut into steps for Qwen. Read this page, then your ticket. The ticket wins where they differ. Nobody can answer
questions: take the simplest reading of the ticket and write it under Decisions in your report.

## Rules
1. Do only your ticket. Later tickets build on it, so finish its steps in order and commit after each one that builds.
2. `g_ow` (src/ow_mode.h) is the whole state of the world. The game is deterministic and is rolled back online. In simulation code: no `rand`, clock,
   float, `getenv` that changes play, or static variable that is kept between frames. Drawing code never writes `g_ow`.
3. Player numbers: a *slot* is the place in the loaded zone (`g_ow.inv[slot]`, `g_ow.hp[slot]`, `g_ow.acts[slot]`). A *player* is global, 0-3
   (`g_ow.dialogue.player[player]`, `g_ow.story.rewards[player]`). `OwZonePlayer(slot)` turns a slot into a player. Mixing them up is the usual bug.
4. Positions: `player_xpos` / `player_ypos` are pixels in the window. World tile = `g_ow.window_x0 + (px >> 4)`, `g_ow.window_y0 + (py >> 4)`.
   `OwTileAt(world column, WINDOW row)`.
5. Line endings: CRLF in smw_00.c, smw_01.c, smw_02.c, main.c, Makefile, smw_rtl.c, common_rtl.c, ppu.c, ppu.h, config.c, config.h, game_menu.c. LF in
   ow_*.c, ow_*.h, coop.c, start_screen.c. Run `file` on a file before you edit it, and keep what it has.
6. The repo is public. Never commit smw_assets.dat, ROMs, or pictures. Never run `make clean`. Never push. Kill only PIDs you started.
7. Reuse what is there. Search for a helper before you write one. Comments only for the why, one line.
8. No text at the pointer. Tell the player with a sound, a small button badge or a banner.
9. Old worlds stay as they are: never change generated ground, or who lives where, in a world made before (rules number, ticket 229).

## How to add saved, shared state
Copy how `plans` (ticket 191) is done. Every place must have the new field, in the same order:
1. The struct (no padding holes: fill with `pad`) and the field in `OwState`, src/ow_mode.h.
2. src/ow_mode.c: `X(name);` in BOTH `OwSaveLoad` and `OwHash`, on the line after `if (g_ow_zone_blob) return` when all zones share it, on the first line
   when it belongs to a slot of one zone.
3. Shared by the zones only: src/ow_zones.c in FOUR places: `SharedBytes`, `OwZonesSave`, `OwZonesLoad`, `OwZonesHash`. Per slot only: `SwapOwSlot` in the same
   file. Leaving one out shows up as a self-check MISMATCH.
4. The world file: a field in `OwSaveData` (src/ow_save.h), written in `OwSaveSerialise` and read in `OwSaveParse` (src/ow_save.c), copied in both directions in
   src/ow_saveio.c (see `d.plans = g_ow.plans` and `g_ow.plans = g_loaded.plans`). Add the bytes to the size counted at the top of `OwSaveSerialise`
   and to `kOwWorldFileMax`. Raise `kOwSaveVersion` by one and read the new part only when `in[5] >=` that number; older files get the default the
   ticket names. Write the change in the list of versions in src/ow_save.h.
5. Extend tests/ow_save_test.c: a round trip with values, and an older file that loads with the default.
6. Raise `kProtocolVersion` in src/coop.c by one whenever play or state changed. Drawing alone does not.

## Checks before you finish
- `make -j8` with no warnings, then `bash /Users/bigman/Github/smw-night/tools/ptest.sh YOUR_WORKTREE` (parallel unit tests; no FAIL line).
- A new pure file ow_x.c gets tests/ow_x_test.c. Look at the Makefile for how the tests are listed.
- Headless game: `bash /Users/bigman/Github/smw-night/tools/runs.sh YOUR_WORKTREE OUTDIR < LIST`, each line "name last_frame ENV=1 ENV2=2|--open-world 1234". It stops
  itself after 110 seconds, writes OUTDIR/name.log and name.png. Use OUTDIR under /private/tmp/owNNN. At most 4 games at once.
- Debug switches: /Users/bigman/Github/smw-night/tools/debug-switches.md. Useful: `SMW_OW_CONSOLE="100:give torch 20;200:tp 40"`, `SMW_OW_PADPLAY`, `SMW_OW_LOG=1`.
- State or play changed: a solo run and a two-player run (`|--open-world 1234 --simultaneous-coop 2`) of 2,000 frames with `SMW_OW_SELFCHECK=1`: "ok", never MISMATCH.
- Drawing changed: open the .png you made and say what you see.

## Report
Write it LAST, only when every step is done: it marks the ticket as finished. Branch, commits, what changed, save and protocol numbers, each check with
its real output, decisions, and what is not done.
