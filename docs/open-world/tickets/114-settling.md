# 114 — Settling: claim a house, respawn there, build in it

Phase: villages · Depends on: 110, 112 · Branch: ow/114-settling (from ow/113-trading) · Status: done · Owner: Codex

Read `docs/open-world/VILLAGES.md` §5 and the defaults V2 and V5.

## Spec
1. **Claim.**
   - The innkeeper (112's role) gets a "Live here?" line. Confirming claims the nearest empty house in that village
     for that **global player** (117's player records). The rule is one house per player: a new claim drops the
     old one.
   - Claims are world state: a small table of (village left, house index, player id), saved in `world.dat` and
     hashed, so they are deterministic online.
2. **Respawn.** A player with a claim respawns at their house floor after death, instead of the world spawn.
   Find the death and respawn path in `src/ow_mode.c` / `src/ow_spawn_game.c`.
3. **Build rights.**
   - Inside your claimed house's bounds, including the walls, mining and placing are allowed. They are refused for
     the rest of the village (110's protection).
   - Other players can't mine your house.
4. **Resident.** `OwIsResident(player, village)` exists for later tickets: better prices (apply a 10% discount in
   113's prices now) and raids (115).
5. **Script.** Add an `SMW_OW_SCRIPT` value: talk to the innkeeper, claim, mine a block of the house (allowed), mine a
   block of another house (refused), then die and respawn at home. Use a debug kill if one exists; otherwise add
   `SMW_OW_KILL=frame`.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. Unit-test the claim table (one per player, re-claim, save round
      trip).
- [ ] The script's log shows claim, allowed mine, refused mine, and respawn at home. Frames viewed and listed (never
      committed).
- [ ] Self-check: 0 mismatches. Online 8/9 at a village, same env on both machines: 0 "diverged" by frame 3,600.

## Done (Codex via the overnight queue, 2026-12-21)
The queue committed e1e2c27 as one commit, marked UNREVIEWED, gate pass.

## Review (Claude, 2026-12-21)
**Accept.**
- **Codex's checks:** 32 tests pass; online 8/9 reached frame 3,600 with 0 divergences.
- **My re-run of script 19** (claim, mine, kill at 700):
  - The log shows "claimed", "mine refused: protected village tile" for another house, and "respawn p0 home house 3".
  - Self-check: 0 mismatches.
- The resident discount touches `ow_trade.c`.
