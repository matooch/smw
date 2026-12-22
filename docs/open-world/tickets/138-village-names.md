# 138 — Village names and a "welcome" banner

Phase: villages · Depends on: 110, 137 · Branch: ow/138-village-names (from ow/int-1222) · Status: done · Owner: Qwen

## Goal
Each village (110) and cavern outpost (116) has a name. When the local player walks into one, a banner shows
"MOSSDALE" (or "OUTPOST: DEEPHOLLOW") for 3 seconds at the top of the screen.

## Today
- `OwVillageAt(seed, x)` (`src/ow_village.h`) gives a village's bounds (`left`, `right`; `count == 0` outside).
  Outposts are in the same file (116).
- The HUD drawing and the name-tag text (137) are in `src/ow_hud.c`.

## Steps
1. **Names.** Build them from two original syllable tables, e.g. {"MOSS","FERN","BRAM","PIP","ASH","WILLOW",...} +
   {"DALE","HOLLOW","FORD","STEAD","BROOK","WICK",...}. Pick from a hash of (seed, village left): deterministic and
   at most 12 letters. Never use Nintendo place names.
2. **Banner.** Render only. Keep a small local, non-simulation variable per local player: the last village left
   they were in. When the player's column is in a village whose left differs from the last one, start a 180-frame
   banner timer.
   - The banner is a dark box with light text, centered near the top, like 137's tags.
   - Leaving a village resets the last-village value to "none".
   - None of this goes into `g_ow`, the snapshot or the hash.
3. **Online.** Each machine draws only its own player's banner.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] A frame shortly after the start with `SMW_OW_FINDVILLAGE=1` shows the banner with a name. A frame with
      `SMW_OW_FINDOUTPOST=1` shows the outpost banner. Viewed, never committed.
- [ ] Self-check walk: 0 mismatches.

## Done and review (Qwen via the runner, Claude review, 2026-12-22)
- 65b89a7: `OwVillageName`, with a test.
- 9f349cb: the banner.

**Accept.**
- **My frames** (seed 1234, frame 60): "ROWANHOLT" over a village, and "OUTPOST: THYMEDOWN" in a cave. Both show 137's
  name tags too.
- Merged into `ow/int-1222`. `make test` passes, the walk self-check finds 0 mismatches, and the build is installed
  (ceed9d0).
