# 117 — Independent players for real: zones in rollback, online, players as global state

Phase: netcode · Depends on: 106 (S11), 107 · Branch: ow/117-zones-in-game (from ow/int-1221) · Status: done · Owner: Codex

## Goal
The owner wants players to roam the world fully independently (PLAN §2.3). Spike 106 proved that one game state per
zone, swapped each frame, works offline (S11). This ticket makes it the real open-world mode, **online included**.
It covers S11 §11 items 1, 3, 4, 6 and 8. The store journal (item 5) is already done by 107.

## Read first
- `docs/open-world/spikes/S11-independent-players.md` on branch `ow/106-spike-independent-players` (all of it, and
  its §11).
- Tickets 106 and 107 (their Done and Review sections).
- `src/coop.c` (the ring, snapshots, hash and join).

## Steps
1. **Merge.** `git merge --no-ff ow/106-spike-independent-players` (Claude does this before the run if the git
   sandbox blocks it). 107's journal replaces the spike's 64-entry edit journal: one store, global, journaled by
   position. Drop the spike's own journal.
2. **Zone container in the rollback state (item 1).**
   - All zones plus the shared state go into `RtlSaveRollbackState` / `RtlLoadRollbackState`, so the co-op ring, the
     self-check and the online hash cover every zone.
   - Zones are always on in open-world mode, and `SMW_OW_ZONES=0` disables them for tests.
   - Online, every peer simulates every zone in a fixed order. Each machine draws the zone of its local player.
3. **Players as global state (item 3).**
   - Inventory, HP, mining, skin and lives are per global player, copied in and out at split and merge.
   - Each zone shows only its own players' HUD.
   - The machine whose player is in a zone plays that zone's sound. Others are muted.
4. **Split and merge rules (item 4).**
   - The thresholds come from the zoom framing, with hysteresis.
   - Merge only when both windows contain both players.
   - Multi-player zones must work.
   - In a merge, keep the target zone's sprites and drop the others'. Hand over the camera.
   - Remove the straggler bubble in open-world mode.
5. **Skip-draw for hidden zones (item 6).** This is the default, with a cap of 4 zones per machine. Measure the frame
   time with 2 and 4 zones.
6. **Windows project (item 8).** Add the new files to `smw.vcxproj` if that project lists sources.
7. **Saves.** One world save with a record per player. That is 107's region folder plus player records in
   `world.dat`. A joiner gets all zones through the existing join path. Check that the 1 MiB start-packet cap
   (`kBufferSize`) still holds with 4 zones of about 301 KB each. If not, compress or raise it, and say which.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, including a new test for the zone container round trip.
- [ ] With `SMW_OW_ZONES=0`, frame 200 is byte-identical to `ow/int-1221`.
- [ ] Offline, 2 local players (`--simultaneous-coop 2` with S11's walk script): they split, play apart, and merge.
      The self-check gives 0 mismatches.
- [ ] **Online 8/9** with the host and the joiner walking apart until they split (add a script if needed), for 3,600+
      frames: 0 "diverged", and each machine's frame shows its own player's zone. Frames are viewed and listed, never
      committed.
- [ ] Frame time with 1, 2 and 4 zones in the report.

## Done (Codex, 2026-12-21; two runs because of a Codex usage limit)
Committed by Claude from Codex's uncommitted work:
- 82b1687: the merge of 106.
- 5cce657: zones in the rollback state and online, protocol 18 with a 2 MiB buffer, and the shared journal with
  per-zone cursors.
- 33a0d10: player identity across zones, skip-draw for hidden zones, a per-zone HUD, and the vcxproj.
- cd53e2b: player records in `world.dat` (v6) and save-bundle validation.

## Review (Claude, 2026-12-21)
**Accept.**
- **Codex's checks:**
  - With zones disabled, frame 200 is byte-identical to `ow/int-1221`.
  - An offline two-player walk splits at frame 214 and merges at 6,964. Over 8,400 frames, 23 self-checks found 0
    mismatches.
  - Online 8/9 with the players walking apart: 0 divergences, and the two peers agree on both positions.
  - A four-player online join of a saved world restores 4 zones with 0 divergences.
  - Frame time with hidden zones skipping drawing: 0.83 ms for 1 zone, 0.92 for 2, 1.07 for 4.
- **My checks:** I viewed the joiner's frame (Luigi in his own zone, his own HUD). I re-ran the walk self-check after
  committing: 0 mismatches.
- **Watch out:**
  - **Protocol 18.** Every machine playing online must run this build.
  - **Save-version clash.** 117's `world.dat` v6 and 109's save v6 collide. Merge them with one combined version.
