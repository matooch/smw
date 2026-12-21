# 109b — Coins: HUD count and debug coin block

Phase: villages · Depends on: 109 · Branch: ow/109b-coins-hud (from ow/int-1221b) · Status: done · Owner: Codex

The rest of ticket 109 (read it), plus porting 109's work onto the integration branch.

**Step 0, the port.** Branch `ow/109-coins` (333b647) is based on `ow/int-1221`. Merging it into `ow/int-1221b`
conflicts in `src/ow_mode.c`, `src/ow_save.c`, `src/ow_save.h` and `tests/ow_save_test.c`, because 117 moved player
data into the v6 player records in `world.dat`.
- Re-apply 109 on this branch by hand: `g_ow.coins` per **global player**, kept in 117's player records (bump the
  record version; keep loading v6 with 0 coins), and the stock coin hooks in `smw_05.c` (CRLF).
- With zones, a player's coins must follow the player across split and merge, like inventory and HP. Read how 117
  copies global player state in and out of zones.

## Steps
1. **HUD.** Show a small coin icon and the number for the local player, left of the hotbar or under the hearts.
   Use the existing HUD drawing in `src/ow_hud.c`: the hearts and the day icon show how to draw small original icons
   and digits. Never use ROM art.
2. **Debug coin block.** `SMW_OW_COINBLOCK=x,y` puts a stock ?-block that holds a coin at that window position
   (Map16 for the question block; find it in `src/ow_items.c` or the stock tables). Hitting it gives coins through
   the stock routine, which the 109 hook counts.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] A frame shows the coin count on the HUD. Hit the debug block (script or walk): the count goes up, shown in a
      frame or the log.
- [ ] Self-check walk: 0 mismatches.

## Done (Codex, 2026-12-21)
Committed by Claude from Codex's uncommitted work:
- 4a3d585: the port onto the 117 player records, with coins following the player across split and merge.
- b2708c9: the HUD count and `SMW_OW_COINBLOCK`.

## Review (Claude, 2026-12-21)
**Accept.**
- **Codex's checks:**
  - 29 test programs pass.
  - Hitting the debug block takes the HUD from 0 to 1, and the count is kept after a reload.
  - Self-checks: a 34,000-frame solo walk and a two-player walk, both 0 mismatches.
  - Online 8/9: 0 divergences.
- **My check:** I viewed the frame after the hit: the coin icon and "1" are next to the hotbar.
- Merged into `ow/int-1221b`.
