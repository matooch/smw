# 108 — Day/night look: tint the picture by the clock (render only)

Phase: villages · Depends on: 049 · Branch: ow/108-day-night-tint (from ow/int-1221) · Status: done · Owner: Qwen

## Goal
The open world gets darker and bluer through dusk and night, and lighter again at dawn, following `g_ow.clock`.
Underground is always somewhat darker. The HUD stays untinted.

Render only: nothing in `g_ram`, the snapshot or the hash changes.

## Background
- `src/ow_clock.h` has `OwDayPhase(clock)`, which returns 0..99. Night is phases 60..99, and a day is 36,000 frames.
- The final pixel colours are made in `src/smw_rtl.c` and `src/snes/ppu.c` (look for `brightnessMult`).
- The HUD is drawn separately (`hudCapture`, `src/ow_hud.c`). Make sure the tint is applied before the HUD overlay,
  or skipped for HUD pixels.

## Spec
1. **A pure function** in a new file `src/ow_tint.c/.h`, with a unit test in `tests/ow_tint_test.c`:
   `OwTint OwTintFor(int phase, int depth_rows)` returns integer multipliers `{r, g, b}` in 0..256, where 256 means
   unchanged.
   - Day (phases 0..49): 256, 256, 256.
   - Dusk (50..59): ramp down.
   - Night (60..89): about 120, 130, 190 (darker and bluer).
   - Dawn (90..99): ramp back up to day.
   - `depth_rows` is how far below the surface the camera is. From 8 rows down, multiply everything by a further
     factor that falls to about 0.6 at 40 rows down and stays there.
   - Integer math only.
2. **Apply it** once per output pixel of the game picture (not the HUD), only in open-world mode: `c = c * m >> 8`
   per channel. For depth, use the camera's world row minus `OwSurface2(seed, camera column)`.
3. **Debug.** `SMW_OW_CLOCK=n` already sets the clock, so use it to check.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. The new test covers day equals 256, night is darker than day,
      the ramps are monotonic, and the depth factor.
- [ ] `SMW_OW_CLOCK=1000` (day, on the surface): frame 200 is byte-identical to the base branch:
      `rm -rf saves; SMW_OW_CLOCK=1000 SMW_OW_WALK=1 SMW_SHOT=200:/private/tmp/ow108/a.bmp:quit ./smw --open-world 1`
      on both branches, then `cmp`.
- [ ] Frames at `SMW_OW_CLOCK=19000` (dusk), `25000` (night) and `34000` (dawn) are viewed and listed. Never commit
      them.
- [ ] Self-check at night (`SMW_OW_CLOCK=25000 SMW_OW_SELFCHECK=1 SMW_OW_WALK=1 ...`): 0 mismatches.

## Done (Qwen via the runner, 2026-12-21, 34 min)
cf4f595 (a pure `OwTintFor` with a unit test) and 87897de (the tint applied to the game picture before the HUD
overlays, in open-world mode only).

## Review (Claude, 2026-12-21)
**Accept.**
- Day (clock 1000): frame 200 is byte-identical to `ow/int-1221`.
- I viewed night (clock 25000): the picture is darker and blue, and the HUD (hearts, moon, hotbar) is untinted.
- Night self-check: 0 mismatches.
