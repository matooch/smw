# 004 — `--open-world SEED` boots straight into a level

Phase: 1 · Depends on: none (can run in parallel with 001–003) · Branch: ow/004-boot-level · Status: todo

## Goal
`./smw --open-world 1234` skips the title, file select and overworld map and drops player 1 into one fixed,
horizontal SMW level. The seed is stored for later tickets. This is PLAN Phase 0 spike S1 made real.

## Context
- `src/main.c:680` `main`; flags parsed around lines 698–747 (`--config`, `--debug`, `--simultaneous-coop`,
  `--coop-host`, `--coop-join`).
- Game modes: `misc_game_mode` (`g_ram+0x100`). Level load: `GameMode11_LoadSublevel_*` (`src/smw_00.c:1286+`),
  `LoadLevel()` (`src/smw_05.c:2339`, calls `LmHook_LoadLevel`), then `GameMode12_PrepareLevel_*`, then
  `GameMode14_InLevel_0086C7` (`src/smw_00.c:599`). Level number: `ow_level_number_lo` (`g_ram+0x13BF`).
- Pick a horizontal level using the normal grassland tileset with few objects; record which one and why in the
  report. Discovery is part of this ticket: read before writing.
- Frame entry: `SmwRunOneFrameOfGame` (`src/smw_rtl.c:2001`).

## Files
- create: `src/ow_mode.c`, `src/ow_mode.h` (`extern bool g_ow_active; extern uint64_t g_ow_seed; void OwBoot(void);`)
- edit: `src/main.c` (parse `--open-world SEED`, call `OwBoot` at the right point)
- edit at most one game file, at most ~15 lines, to redirect the boot (comment why at the edit)
- write: `docs/open-world/spikes/S1-boot-into-level.md` (what you found: the path from boot to in-level, RAM set)

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] `./smw --open-world 1234` reaches in-level control within 5 s with no title/file/map screen; Mario moves.
- [ ] `./smw` without the flag behaves exactly as before (title → file select).
- [ ] The built-in RAM comparison against the emulated game reports no mismatch counter in normal play without the
  flag. (With the flag a mismatch is expected later; note whether it already appears.)
- [ ] Spike note exists and names every RAM variable written.

## Out of scope
Generated tiles, co-op, menus.
