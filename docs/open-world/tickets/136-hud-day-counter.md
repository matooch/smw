# 136 — HUD: show the day number next to the sun/moon

Phase: villages · Depends on: 049 · Branch: ow/136-hud-day-counter (from ow/int-1222) · Status: done · Owner: Qwen

## Goal
Players can't tell how many days have passed. Raids (115) and coin block refills (127) work by day. Show "D3" (day 3)
next to the HUD's sun/moon icon.

## Today
The HUD is in `src/ow_hud.c`. Find where the sun/moon day icon is drawn (049) and how the coin count (109b) draws its
digits.

## Steps
1. **Day number.** It's `g_ow.clock / kOwDayFrames + 1`: day 1 at the start.
2. **Drawing.** Draw "D" and the number right after the sun/moon icon, with the same small digit drawing the coin
   count uses. Up to 4 digits; above 9,999 show 9999.
3. **Render only.** Read `g_ow.clock`, and change no simulation state. Frames with the clock at day 1 change only in
   those few HUD pixels.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] A frame with `SMW_OW_CLOCK=0` shows D1, and one with `SMW_OW_CLOCK=` 3 days' worth of frames
      (3 × `kOwDayFrames`) shows D4. Both viewed, never committed.
- [ ] Self-check walk: 0 mismatches.

## Done and review (Qwen via the runner, Claude review, 2026-12-22)
30b1881: `ow_hud.c` only (19 lines). **Accept.**
- **My frame:** `SMW_OW_CLOCK=108000` (3 days) shows "D4" above the sun icon.
- Merged into `ow/int-1222`. Walk self-check: 0 mismatches. Installed (42e4eb3).
