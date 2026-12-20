# 049 — Day/night clock

Phase: 4 · Depends on: 040 · Branch: ow/049-day-night · Status: todo

## Goal
The open world has a deterministic day/night clock. It feeds the spawn rules (`night` in `OwSpawnPick`, ticket 040)
and the HUD.

## Context
- All simulation state lives in `g_ow` (`src/ow_mode.h`). Each field is listed in `OwSaveLoad` and `OwHash`
  (`src/ow_mode.c`), so rollback and the online hash cover it.
- The save file is versioned in `src/ow_save.c`. Phase 3 made it v2, and v1 still loads.

## Files
- **new:** `src/ow_clock.c`, `src/ow_clock.h`, `tests/ow_clock_test.c` (pure: no game headers)
- **edit:**
  - `src/ow_mode.h`, `src/ow_mode.c`: a `uint32_t clock` field, advanced once per simulated frame in the open-world
    frame hook, and added to `OwSaveLoad` and `OwHash`;
  - `src/ow_save.c`: save v3 adds the clock; v1 and v2 still load with clock 0;
  - `src/ow_hud.c`: a small sun or moon icon (original pixel art from Fill) left of the hearts;
  - `Makefile`: only if a new source needs listing.
- **do not touch:** everything else.

## Spec
- `kOwDayFrames = 60*60*10` (a 10-minute day at 60 fps): 0..59% is day, 60..99% is night.
- `bool OwIsNight(uint32_t clock)`: true from frame 0.6×kOwDayFrames to the end of the day (integer math).
- `int OwDayPhase(uint32_t clock)`: 0..99, the percent through the day.
- `SMW_OW_CLOCK=N` (debug, offline) sets the start clock, so night can be tested without waiting.
- Integers only.

## Acceptance
- [ ] No warnings, and `make test` passes. The new test covers the day/night boundaries, wrap-around and the phase.
- [ ] Save round trip: the save test saves and loads the clock; a v2 save loads with clock 0.
- [ ] `SMW_OW_SELFCHECK=1 SMW_OW_WALK=1 ./smw --open-world 1234`: 0 mismatches over 30 s.
- [ ] Online scripts 8/9 (host plus joiner) to frame 2,400: no "diverged" in either log.
- [ ] A frame dump at night (`SMW_OW_CLOCK=30000`) and by day shows the moon and the sun.
- [ ] CRLF kept in every file that had it.

## Out of scope
Palette darkening, spawning (050).

## Review (Claude, 2026-12-20)
Qwen (5741680 … 4f12eb6, 6 commits). Verdict: **accept.**
- The pure clock and its tests are good. `g_ow.clock` steps once per simulated frame and is in `OwSaveLoad` and `OwHash`.
- Save v3 stores the clock right after ypos; v1 and v2 load with clock 0. `SMW_OW_CLOCK` overrides a saved clock, as the other debug variables do.
- Frames viewed: a sun by day (clock 1000) and a crescent moon at night (30000), left of the hearts.
- Self-check started at 21590, so it crossed into night: 7 ok, 0 mismatches. Online scripts 8/9 to frame 2,400: no divergence. `make test` ×11.
