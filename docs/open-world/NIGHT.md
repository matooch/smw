# Overnight tickets 193-212 (2026-12-24)

Shared brief for every ticket from the owner's play notes of 2026-12-24. Read this, then your ticket. Nobody can answer questions
tonight: take the decision the ticket gives, or the simplest one that fits the owner's words, and write it under Decisions.

## The game in short
A Terraria/Minecraft-like open world inside a C port of Super Mario World. `g_ow` (src/ow_mode.h) is the whole open-world state. The
simulation is deterministic, with rollback online. Players far apart live in separate *zones* (src/ow_zones.c): each zone is a full
snapshot of the game that is loaded, run and saved every frame. "It is Mario after all": jumping has to stay the heart of it.

## Hard rules
1. **State.** Anything that changes the game lives in `g_ow` and is covered by all of: OwSaveLoad, OwHash, the zone save/load/hash
   lists, and `SharedBytes` when it is shared by the zones (src/ow_zones.c). No clock, `rand`, float or local setting in simulation
   code. Drawing never writes game state.
2. **Versions.** If the world file changes, raise its version by one from what your worktree has, and keep loading every version it
   loads now (41 and later); extend tests/ow_save_test.c as earlier versions did. If what is sent or simulated online changes, raise
   the co-op protocol by one (src/coop.c). Say both numbers in the report.
3. **Old worlds stay as they are.** Never change ground a player may have seen or built on. A change to generated terrain or to who
   lives in a village applies only to worlds made after it, through a rules number stored in the world file (ticket 203 or 205,
   whichever comes first, adds it; the later one reuses it). A missing number means an old world.
4. **Line endings.** CRLF in smw_00.c, smw_01.c, smw_02.c, main.c, lm.c, Makefile, smw_rtl.c, common_rtl.c, ppu.c, ppu.h, config.c,
   config.h, game_menu.c, smw_player_setup.c. LF in ow_*.c, coop.c, start_screen.c. Check with `file` before editing, and keep it.
5. **ROM data.** The repo is public. Never commit smw_assets.dat, ROMs, or anything made from them, including screenshots. New art is
   original pixel art in the style of the game (docs/open-world/ART.md).
6. Never run `make clean` (it deletes the assets link). Don't touch other worktrees, /Applications,
   ~/Library/Application Support/SMW or ~/Github/smw-work. Kill only processes you started, by PID. Never push.
7. Smallest complete change in the style of the code around it. Reuse helpers. Comments only for the why.
8. No text at the pointer (the owner's rule): show what is possible with a small button badge, a highlight or a sound.
9. Controls: a controller always follows the SNES layout by position. Y run and interact, B jump, A spin jump and talk, X pack, right
   trigger break, left trigger place, right stick selector. Mouse: left break, right place and use. Draw button names through
   `OwPadName`, so they fit the controller in use.

## Testing
- Build `make -j8`; unit tests `bash /Users/bigman/Github/smw-night/tools/ptest.sh WORKTREE` (parallel; any FAIL line is a failure).
- Headless game: `bash /Users/bigman/Github/smw-night/tools/runs.sh WORKTREE OUTDIR < LIST`. Debug switches and scripts:
  /Users/bigman/Github/smw-night/tools/debug-switches.md. Look at the pictures you make.
- Every simulation change: one run with `SMW_OW_SELFCHECK=1` over 3,000 frames or more with 0 mismatches, and one online pair
  (`--coop-host` / `--coop-join`) that stays in step.
- Scripts you add use free numbers from 244-279. Add your own unit test for new logic.

## Report
What changed, versions, commands with real output, picture paths, decisions, and what is not done or not checked.
