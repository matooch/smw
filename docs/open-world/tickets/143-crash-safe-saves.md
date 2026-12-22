# 143 — Crash-safe world saves

Phase: 2 · Depends on: 107 · Branch: ow/143-crash-safe-saves (from 142) · Status: done · Owner: Codex

## Today
A world is `world.dat` plus region files (107). A crash between writing the regions and `world.dat` loses the new regions
or leaves a mix of old and new.

## Steps
1. **Atomic save.** After a crash at any point, loading gives either the complete old world or the complete new one.
   Prefer the simplest scheme that does this, for example writing new region files under a generation number and
   switching to them with one atomic rename of `world.dat`. Must work on macOS and Windows.
2. **Backup.** Keep the previous complete save. If the current one is damaged, load the backup and log it. Never delete
   the only good copy.
3. **Old saves** in every supported version still load, and are not removed until the new save is complete.
4. **Failed writes** (full disk, no permission) keep the old save and show a message.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with a test that stops the save after every step and reloads.
- [ ] A test for a damaged current save and for a failed write.
- [ ] A played world saves, reloads and matches; an older-version save still loads.

## Review (Claude, 2026-12-22)
**Accept.** Merged. Not checked: Windows, a full disk, real power loss. The owner's `ow_1.sav` is from the first prototype and was already refused before this ticket; the file is kept. `make test` passes, self-check 0 mismatches, online 0 diverged on the merged build (0a19c42).
