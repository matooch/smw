# 096 — Zoom: cap the zoom per framing (no smeared edges)

Phase: camera · Depends on: 092 · Branch: ow/096-zoom-wide-framings (from ow/deep-zoom-int) · Status: done · Owner: Qwen

## Problem
The PPU buffer has 172 extra columns on each side (`kPpuExtraLeftRight`). A zoomed view needs
`(width * 100 / zoom - 256) / 2` columns each side. Where that is more than 172, the edge pixels are stretched into
smeared bands. Spike S10's "Wider framings" table (in `docs/open-world/spikes/S10-zoom.md` on this branch) shows
which combinations fail: 16:9 at 66% and 50%, and 21:9 at 75%, 66% and 50%.

## Fix (smallest)
The zoom that is actually applied becomes the smallest zoom that still fits, given the current output width
(`g_snes_width`, from the framing setting):
- Compute it in render code where the open-world zoom target is set (`SmwOwSetZoomPct` / the easing in
  `src/smw_rtl.c`): `max(chosen, ceil(width * 100 / (256 + 2 * 172)))`.
- The menu still shows the chosen value. When it is capped, the menu row says so, for example `50% (66% at 16:9)`,
  if that is easy; otherwise skip the label and say so in the report.
- `SMW_OW_ZOOM` is capped the same way.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] Zoom 100 is byte-identical to the base (frame 200 `cmp`, as in ticket 092).
- [ ] With 16:9 framing (set it in a temporary `smw-menu.cfg`, then delete that file) and `SMW_OW_ZOOM=50`, a
      `SMW_SHOT_FULL=1` frame dump has no smeared edge bands. The report includes the frame path (never commit
      images) and the capped zoom that was printed or computed.

## Done (Qwen via the runner, 2026-12-21, 43 min)
fcce750: the zoom applied is capped at the smallest zoom that fits the framing's buffer. The menu shows
"50% (67% at 16:9)" when it is capped.

## Review (Claude, 2026-12-21)
**Accept.**
- Zoom 100: frame 200 is byte-identical to `ow/deep-zoom-int`.
- I viewed 16:9 with 50% chosen: the cap applies, and there are no smeared edge bands.
- Note: it is based on `ow/deep-zoom-int`, not `ow/int-1221`. Merge it into the next integration.
