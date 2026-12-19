# 019 — Spike S2: every world position in RAM

Phase: 2 · Depends on: Phase 1 · Branch: ow/019-spike-positions · Status: todo

## Goal
A note listing every RAM variable that holds a level X position or a level-tile index, so that 021 can shift them
all when the window is re-based.

## Context
- PLAN 2.1 option A and spike S2.
- Look in `src/variables.h` and the sprite, bounce, extended, cluster, score, minor-extended, smoke, coin and
  spinning-coin tables. Also check the camera, layer 1/2/3 positions, scroll streaming state (0x45–0x55), Yoshi,
  the carried sprite, the co-op extra player contexts (`smw_rtl.c`, which keeps per-player copies), the sprite load
  status table (which level sprites have spawned), and anything in `g_ow`.
- For each variable give: name, address, width, low/high byte split (SMW often splits X into lo and hi tables), and
  how to shift it by +/- N×256 pixels. Also note any state the re-base must reset instead of shift (for example, the
  VRAM upload queue).
- Prove the list: a debug env `SMW_OW_SHIFT_TEST=1` (on this spike branch only) shifts every listed variable by
  +4096 and then −4096 px every 120 frames, without moving tiles. The game must look and play the same, and the
  self-check must pass. A missed variable shows up as a teleport or a desync.

## Files
- create: `docs/open-world/spikes/S2-positions.md`, plus a throwaway `src/ow_shift.c` (may be reused by 021)

## Acceptance
- [ ] The note is written, with every variable and its file:line.
- [ ] The shift test ran 3,600 frames with Mario, a Yoshi and a carried shell on screen, with no visible jumps
  (`SMW_SHOT` PNGs before and after a shift) and the self-check clean.

## Out of scope
Moving tiles (021).

## Review (Claude, 2026-12-19)
A Sonnet subagent did this on `ow/019-spike-positions` (415720b, 111a570, 14bb531). Verdict: **accept.**
- The note `spikes/S2-positions.md` lists every world X position. `OwShiftWorld(screens)` in `src/ow_shift.c`
  shifts them, and `SmwShiftCoopState` shifts the co-op state outside `g_ram`.
- Proof:
  - 37 shifts of ±16 screens, across 3 scenes (shell, Yoshi, 11 sprite kinds), with the self-check clean.
  - The diff runs compare all of RAM, VRAM and the rollback state: 0 bytes differ in 1P, 2P and 4P. Only 5 bytes
    differ, and nobody reads them.
  - Leaving variables out on purpose shows up in the diff, so the test can catch a miss.
- `make -j8` gives no warnings, `make test` passes, and line endings are kept.
- Rules for 021:
  - Re-base by a multiple of 4 screens: layer 1 VRAM is a 512 px ring, and layer 2 moves at half speed. 8 screens
    is fine.
  - Item memory and subscreen exits are per-screen tables that must move with the tiles.
  - A full layer 1/2 redraw path cheaper than `InitializeLevelLayer1And2Tilemaps` is needed.
