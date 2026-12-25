# 221 — You wake at home, in your bed, or where the world began

Part of: 200 · Agent: Sonnet · Branch: ow/221-death-wake · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "You respawn back at your base (if you have established a home at a village), otherwise at the original spawn point."

## Files
src/ow_mode.c

## Facts
`OwRespawn` sends a player with a home or a bed there: `OwZoneReturnHome(player)` when `g_ow_zones`, else `OwReturnHome`. Without either it looks for the column nearest to `g_ow.spawn_x` inside the
loaded window, so somebody who dies far away wakes far away. That is the fault.

## Steps
1. Without a home or bed, when `g_ow.spawn_x` is not within the window (keep a margin of 16 columns), use the same way as home and bed: `OwZoneReturnHome(player)` or `OwReturnHome(player)`.
2. `OwReturnHome` goes to `OwReturnBed` when there is no home. In `OwReturnBed`: when there is no travel, no stronghold warp and no valid bed (`OwBedOpen(player)`), use x = `g_ow.spawn_x`, floor =
   `OwSurface2(g_ow.seed, x)`. Someone may have dug or built there: search outward from x, up to 24 columns, for a floor with two free tiles above, after the window is loaded. `OwReturnHome` has
   such a search for houses. Log "ow respawn p%d spawn at %d,%d".
3. Order stays: a lit lantern in a stronghold or boss room, own home, bed, first spawn. Beds in a town of your own count as beds already.

## Accept
- [ ] Runs: teleport 600 columns away with SMW_OW_CONSOLE (`tp`), die: wakes at the spawn column. The same with a bed slept in, and near the spawn. Paste the log lines.
- [ ] Two players 600 columns apart, one dies: the other's zone goes on undisturbed.
- [ ] Self-check for both.
