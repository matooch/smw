# 139 — Raid HUD: raiders left

Phase: villages · Depends on: 115 · Branch: ow/139-raid-hud (from ow/int-1222) · Status: todo · Owner: Qwen

## Goal
During a raid (115), players can't tell how many raiders are left. Show "RAID 4/6" (raiders alive / the raid's total)
under the "RAID!" banner area while a raid near the local player is active. Show "RAID WON" for 3 seconds when all
raiders are dead.

## Today
- Raid state is in `g_ow`: `raider[12]` (`OwRaider`) and `raid_left` (`src/ow_mode.h`). The raid code is in
  `src/ow_mode.c` / `src/ow_village.c`: search `raid`.
- The "RAID!" banner (115) and the HUD drawing are in `src/ow_hud.c`.

## Steps
1. **Counts.** Find how 115 knows a raider is alive (a sprite slot and status, or a flag in `OwRaider`). Count the
   live ones and the raid's total.
2. **Drawing.** Draw "RAID n/m" near the top center while a raid is active and the local player is within the raid's
   village range. Use the existing HUD text.
3. **"RAID WON".** When the count reaches 0, show "RAID WON" for 180 frames. Keep a local render-only timer, never
   simulation state.
4. **Render only.** Nothing in `g_ow`, the snapshot or the hash.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] A frame with `SMW_OW_FINDVILLAGE=1 SMW_OW_RAID=1 SMW_OW_CLOCK=20910` (seed 1234), a little after frame 720,
      shows "RAID n/m". Viewed, never committed.
- [ ] Self-check during the raid: 0 mismatches.
