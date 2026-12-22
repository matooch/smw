# 133 — Sleeping in a bed sets your respawn

Phase: villages · Depends on: 114, 126 · Branch: ow/133-bed-respawn (from ow/int-1222) · Status: done · Owner: Qwen

`VILLAGES.md` §2: the innkeeper's bed skips the night **and sets your respawn**. 126 did the first part only.

## Today
- **Sleeping.** 126 is in `src/ow_mode.c`: search `OwAtBed` and `sleeping`.
- **Home respawn.** 114's home respawn for a player with a claim is in `src/ow_mode.c` (search `respawn p0 home` /
  `claim`).

## Steps
1. **A bed respawn point.** Add a per-player bed respawn point to the player records: world column, floor row and a
   valid flag. It's saved and hashed. Follow how 114 stores claims, and bump the save version by one, keeping older
   saves loading (with no bed point).
2. **Setting it.** When a player goes to sleep (126's code), store the bed's position as their bed respawn point.
3. **Using it.** On respawn, the order is:
   1. the claimed house (114);
   2. otherwise the bed respawn point;
   3. otherwise the world spawn.
4. **Losing it.** If the bed tile is gone (mined or blasted), the point is ignored and cleared at respawn.
5. **Test.** Extend `tests/ow_save_test.c` with a round trip and an older-version load.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] Log: script 24 (sleep) with `SMW_OW_KILL=600` (114's debug kill) and **no** claim shows the respawn at the bed.
      Add a log line like 114's `respawn p0 home`.
- [ ] Self-check during the script: 0 mismatches.

## Done and review (Qwen via the runner, second try, Claude review, 2026-12-22)
81c8d8f: the bed respawn point in the player records (save v12), with its tests. **Accept.**
- **My run:** script 24 with `SMW_OW_KILL=600`, no claim: "ow respawn p0 bed at -2123,16", and self-checks give 0
  mismatches.
- **Merge:** into `ow/int-1222` this conflicts with 134's save version, which is also v12. Ticket 135 resolves it.
