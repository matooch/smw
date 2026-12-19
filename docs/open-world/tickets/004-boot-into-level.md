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

## Review (Claude, 2026-12-19)
Verdict: **changes** (branch `ow/004-boot-level`, commits e31cbf3, 53251c3).
- Scope is right: one game-file hook (`src/smw_00.c`, 7 lines), flag parse in `src/main.c`, logic in
  `src/ow_mode.c`. `make -j8` has no compiler warnings. `./smw` and `./smw --open-world 1234` both run 7 s with
  no output or crash. Spike note is thorough.
- **1 (blocking).** `make test` fails: the test target links every `src/ow_*.c`, which now includes `src/ow_mode.c`.
  That file pulls in game headers (`src/types.h` has `#pragma warning`, an error under `-Werror`). Fix in the
  Makefile: build tests from the pure modules only, e.g. `OW_SRCS = $(filter-out src/ow_mode.c,$(wildcard src/ow_*.c))`.
  Rule from now on: `src/ow_mode.c` is the only open-world file that may include game headers.
- **2.** Level 0x01 is probably **Vanilla Secret 2**, not Donut Plains 1 (Donut Plains 1 is usually 0x15). Do not
  change the level; fix the name in `src/ow_mode.c` and the spike note to "level 0x01" unless the owner's visual
  check says otherwise.
- **Owner check (pending):** `./smw --open-world 1234` goes black → straight into a level with Mario controllable;
  plain `./smw` still shows the normal boot.
- For ticket 010: `g_ow_boot_done`, `g_ow_active` and `g_ow_seed` live outside `g_ram`, so outside rollback
  snapshots. Fine for now.

## Re-review (Claude, 2026-12-19)
Verdict: **accept, pending the owner's visual check** (commits 3427d56, 9b7b985). Tests now build from the pure
modules only (`src/ow_mode.c` filtered out); the level is named "level 0x01" in code and spike note. `make -j8`:
no compiler warnings. `make test`: ok ×3. `./smw` and `./smw --open-world 1234` both run 6 s with no output.

## Owner visual check (2026-12-19)
**Fails.** `./smw --open-world 1234` shows a level with two winged green Koopas, but **no Mario**. Verdict back to
**changes**. Qwen's trace had Mario at y = 352 for the whole run, walking right and then falling into a pit, so
he probably exists but is off camera or not drawn. Things to check: Mario vs. the camera (`mirror_current_layer1_xpos/ypos`),
whether player graphics/OAM are uploaded on this path, and what the stock overworld → level entry sets that
OwBoot skips.

## Fix round (Sonnet subagent, 2026-12-19)
Qwen's session was stopped. A Sonnet subagent fixed the bug on `ow/004b-mario` (76c80b7), branched from 9b7b985.
- **Cause:** Mario's graphics (GFX32/33) are decompressed into `g_ram+0x2000` by mode 1 (Nintendo Presents), and
  OwBoot skips mode 1. Mario was in OAM, but his tiles were blank.
- **Fix:** one call, `GraphicsDecompressionRoutines_DecompressGFX32And33()`, in OwBoot.
- **Evidence from the trace:** Mario's OAM is at screen (16,160). After the fix, VRAM holds 247 nonzero player-tile words
  (0 before). He walks right and the camera scrolls.
Verdict: **accept, pending the owner's visual check.**
- Merged locally with the 006 → 007 → 011 chain into `ow/phase1-int` (37228be). It auto-merged.
- On that branch: `make -j8` has no warnings, `make test` is ok ×3, and the self-check passes.

## Owner check (2026-12-19)
**Passes** on `ow/phase1-int`. Mario is visible and walks. A Yoshi in the level also works (level sprites; ticket 005 removes them).
