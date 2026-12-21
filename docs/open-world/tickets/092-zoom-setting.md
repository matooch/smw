# 092 — In-game zoom setting (render only)

Phase: camera · Depends on: 091 (S10) · Branch: ow/092-zoom-setting (from ow/091-spike-zoom) · Status: done · Owner: Qwen

## Goal
The player picks the open-world zoom in game instead of with the `SMW_OW_ZOOM` env var. The levels are 100, 75, 66
and 50%. This is render only: nothing in `g_ram`, the snapshot or the hash changes.

Read `docs/open-world/spikes/S10-zoom.md` on this branch first. It explains the prototype (`SMW_OW_ZOOM` in
`src/main.c` / `src/smw_rtl.c`).

## Steps
1. **Setting.** Add a "Zoom" row to the L+R game menu (`src/game_menu.c`). Copy how the "framing" row is added,
   drawn, changed and saved in `smw-menu.cfg`.
   - Values: 100%, 75%, 66%, 50%. The default is 100%.
   - Show the row only in open-world mode, or show it always and apply it only in open-world mode, whichever is
     simpler. Say which in the report.
2. **Key.** Add a desktop key that cycles the zoom. Use `Z` if it is free. Check the existing key bindings first and
   pick another key if `Z` is taken.
3. **Easing.** Move from the current zoom to the target by a fixed step per frame, about 8 frames for a full change.
   Integer Q8, in render code only.
4. **Fallback.** `SMW_OW_ZOOM` still works and overrides the setting, for tests.
5. With zoom at 100%, the picture must be byte-identical to the base.

## Out of scope
4x/3x render scales, the world edge (104), widescreen limits (096) and sprite bands (097).

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] With zoom 100 and no env var, a frame dump is byte-identical to the base branch:
      `rm -rf saves; SMW_OW_WALK=1 SMW_SHOT=200:/private/tmp/ow092/a.bmp:quit ./smw --open-world 1`, built on both
      branches, then `cmp`.
- [ ] With `SMW_OW_ZOOM=50`, the self-check walk gives 0 mismatches
      (`SMW_OW_SELFCHECK=1 SMW_OW_WALK=1 SMW_SHOT=2400:...:quit`).
- [ ] The report says which key was used, and how the menu row was saved and loaded (the `smw-menu.cfg` key name).

## Done (Qwen via the runner, 2026-12-21, 29 min)
Branch `ow/092-zoom-setting`:
- a9ead44: integer Q8 easing.
- 3d0b5e3: a Zoom row in the L+R menu, saved as the last field of `smw-menu.cfg`. The **G** key cycles it, because Z is
  the B control.
- fdd6ea5: applied only while the open world is active.

`SMW_OW_ZOOM` still overrides it.

## Review (Claude, 2026-12-21)
**Accept.**
- I re-checked that zoom 100 is byte-identical to the 091 base at frame 200.
- Merged with 103 into `ow/deep-zoom-int` (6ddab64): the walk self-check is ok, and a 50% dig underground gives 0
  mismatches.
- The rows outside the 27-row window still show the backdrop. That is 104, queued for Qwen.
