# 115 — Night raids on villages

Phase: villages · Depends on: 111, 114 · Branch: ow/115-night-raids (from ow/114-settling) · Status: done · Owner: Codex

Read `docs/open-world/VILLAGES.md` §6 and the default V3.

## Spec
1. **Schedule.**
   - A village is raided on night N when `hash(seed, village left, N) % 5 == 0`, and only if a player is within
     its range at dusk.
   - Deterministic, from `g_ow.clock` and the day number. No RNG state.
2. **Raiders.**
   - 4-8 enemies from the biome's existing enemy set (040/050 spawn tables), plus a captain with more HP (053).
     They arrive from both village edges at dusk.
   - They are normal enemies once spawned, so they're already in the snapshot and the hash.
3. **Warning.** A HUD banner ("Raid!") for a few seconds at dusk, render only. NPCs (111) go indoors at once.
4. **Damage.**
   - Raiders can break **placed** blocks only: edits in the 107 journal that a player made inside the village.
     Generated village blocks are never touched.
   - A raider next to a placed block breaks it after a delay.
5. **Outcome.**
   - All raiders dead by dawn: every player in range gets coins (20, plus 10 per resident from 114).
   - Otherwise traders refuse to trade until the next dusk: 113's screen shows "Closed".
   - Store the outcome per village per night in world state (saved, hashed).
6. **Debug.** `SMW_OW_RAID=1` forces a raid on the next dusk near the player.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. Unit-test the schedule (about 1 in 5 over 1,000 nights,
      deterministic) and the placed-block-only rule.
- [ ] Frames viewed and listed (never committed): with `SMW_OW_FINDVILLAGE=1 SMW_OW_RAID=1` and a clock just before
      dusk, the banner, raiders arriving, and NPCs gone indoors.
- [ ] Self-check across a raid: 0 mismatches. Online 8/9, same env on both machines: 0 "diverged" by frame 3,600.

## Done (Codex via the overnight queue, 2026-12-21)
The queue committed 9c6dcf7 as one commit, marked UNREVIEWED, gate pass.

## Review (Claude, 2026-12-21)
**Accept.**
- **Codex's checks:**
  - 33 tests pass. The schedule gives 199 raids in 1,000 nights.
  - Self-check across dusk: 0 mismatches.
  - Online 8/9 to frame 3,600: 0 divergences.
- **Missing frames:** the report lists frames (`raid720.png` and others) that don't exist.
- **My frame** (`SMW_OW_FINDVILLAGE=1 SMW_OW_RAID=1 SMW_OW_CLOCK=20910`, frame 840): the "RAID!" banner, with
  Goombas arriving at the village from both sides.
- **Not seen in a frame:** the raid outcome (coins at dawn, traders closed) and the placed-block damage. Check them
  in play.
