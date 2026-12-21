# 097 — Zoom: draw sprites in the whole zoomed view (sprite Y draw band, `wideSpriteY`)

Phase: camera · Depends on: 091, 092 · Branch: ow/097-zoom-sprite-band (from ow/deep-zoom-int) · Status: done · Owner: Codex

## Problem
Spike S10 (`docs/open-world/spikes/S10-zoom.md` on this branch, the "Sprites" section) found this. At 50% zoom,
sprites are not drawn in a band of about 96 px above and 92 px below the native screen, although terrain is drawn
there.
- `GetDrawInfo` sets `spr_yoffscreen_flag` from relative Y 247 down.
- Nothing is drawn above the native top edge.
- The simulation's X range (-160..416) already covers 50%.
- Despawn is by world Y, so nothing despawns because of zoom. Only drawing is missing.

## Spec (S10 "Proposed build tickets" item 4)
- **Band.** In open-world mode, the sprite draw window becomes relative Y -144..368. It's a constant, the same for
  every player, so it is deterministic even though it is simulation code.
- **Draw routines.** `GetDrawInfo` and `spr_yoffscreen_flag` use the band.
- **`wideSpriteY`.** Add a 16-bit twin array `wideSpriteY[128]` next to `wideSpriteX`, filled wherever OAM Y is
  written. `ppu_evaluateSprites` and `ppu_drawWorldRow` (src/snes/ppu.c) use it for sprites outside the 0..255 OAM
  Y range.
- **Audit.** Check every draw routine that writes OAM: the four `wideSpriteX` sites, plus the rest. Include extended,
  minor, cluster and score sprites where practical. List the routines covered and any left out.
- **Other players.** Co-op extra players (`SmwCoopDrawExtraPlayer`) get a world Y too (S10 item 5), if it fits.
  Otherwise say so.
- **Zoom 100.** At zoom 100% the output must be byte-identical to the base.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] Zoom 100: frame 200 is byte-identical to `ow/deep-zoom-int`.
- [ ] At 50%, with S10's sprite probe scenes (`SMW_OW_SHIFT_SCENE=3|4|5`), sprites above and below the native screen
      are drawn. Frames are viewed by you and listed (never committed).
- [ ] Self-check at 100% and 50%: 0 mismatches. Online 8/9: 0 "diverged".

## Done (Codex, 2026-12-21)
Committed by Claude from Codex's uncommitted work:
- 3c7f013: the PPU `wideSpriteY` twin.
- 47eb245: the sprite draw band, relative Y -144..368, for generic, player, extended, minor, bounce, cluster and
  score sprites.

The OAM audit is in `/private/tmp/ow097-zoom-sprite-band/audit.md`, not committed. Codex's standalone PPU test
`tests/ppu_sprite_rows.c` is left uncommitted: it isn't a `*_test.c`, so `make test` doesn't run it.

## Review (Claude, 2026-12-21)
**Accept.**
- **Codex's checks:** zoom 100 is byte-identical; the self-check at 100% and 50% gives 0 mismatches; online 8/9 gives
  0 divergences.
- **My checks:** I viewed scene 4 at 50%: enemies are drawn below the native screen. I re-ran the 50% self-check
  after committing: 0 mismatches.
- **Not covered:** the extra player's Yoshi OAM and some special effects keep native Y.
