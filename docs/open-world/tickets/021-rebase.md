# 021 — Window re-base: walk the whole world

Phase: 2 · Depends on: 019, 020 · Branch: ow/021-rebase · Status: todo

## Goal
Players can walk across all 2,048 columns. When they near a window edge, the window shifts by 8 screens (128
columns) in one frame, with no visible jump, and edits persist.

## Context
- 019's note lists every position to shift; reuse `ow_shift.c`. 020 gives `OwFlushWindow`, `OwLoadWindow` and
  `window_x0`.
- The re-base is a simulation event: it runs at the same frame on every machine, decided only from game state, and
  rolls back.

## Spec
- Trigger: the leftmost player is more than 384 columns into the window, the rightmost player is still within it,
  and x0 + 512 < 2048. Then shift right by 128. Mirror the rule for the left side.
- If players are spread too far apart to shift, don't shift; existing co-op leash behaviour applies.
- Order: flush window → x0 += 128 → load window → shift every position by −2048 px → reset VRAM streaming so the
  visible screen redraws (find SMW's full-redraw path for layer 1; the shift test in 019 tells what is needed).
- World edges: columns 0–1 and 2046–2047 are walls. Remove the walls inside the window at 510–511 once the window is
  not at the world edge (`OwDigAllowed` must use world coordinates).

## Files
- create: `src/ow_rebase.c/.h`
- edit: `src/ow_level.c`, `src/ow_aim.c/.h` (world-edge rule) and tests, one per-frame call site (≤ 5 lines)

## Acceptance
- [ ] No warnings, and `make test` passes.
- [ ] A scripted run walks right from column 16 to 2,000 and back. Holes dug at columns 100, 700 and 1,500 are there
  on the way back, and `SMW_SHOT` PNGs around each re-base show no jump.
- [ ] The §6 online run includes re-bases with edits on both sides, with no divergence. The self-check is clean
  across re-bases.

## Out of scope
Saves (022) and vertical re-base.

## Review (Claude, 2026-12-19)
A Sonnet subagent did this on `ow/021-rebase` (6b5cacc, b80e6d4), on top of 020+019. Verdict: **accept.**
- `OwRebaseDir` is the pure rule, tested with no ping-pong. `OwRebaseStep` runs per frame in level mode and does:
  flush, load ±128 columns, `OwShiftWorld(∓8)`, then move item memory and exits.
- No redraw is needed: the shift is a multiple of 4 screens, so VRAM already matches. Frame dumps across a re-base
  are pixel-identical to a run with the re-base turned off.
- `OwDigAllowed` uses world coordinates now.
- I merged it into the UI chain as `ow/phase2-int` (79a0524). There were three small conflicts; its scripts 3|4 are
  now `SMW_OW_SCRIPT=8|9`.
- On the merged branch I ran these myself:
  - `SMW_OW_WALK=1` with the self-check: 55 windows ok, 0 mismatches, holes at columns 111, 703 and 1,502 dug, and
    re-bases out to x0=1536 and back.
  - The online run with scripts 8/9: 19,200 frames, 21 re-bases, 0 divergence, 0 waits.
- Found by the agent: the level timer killed Mario at about 12,000 frames. It is fixed in f165aea: the timer is
  gated on `!g_ow.active`.
- Follow-ups: players more than 384 columns apart have no wall at the window edge; item memory and exits aren't
  exercised.
