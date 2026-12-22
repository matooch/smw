# 083 — Puzzle parts: switches, doors, locked doors, push blocks, timed platforms

Phase: 11 · Depends on: 080, 081 · Branch: ow/083-puzzle-parts · Status: done · Owner: Codex

Read `docs/open-world/STORY.md` §3 ("Puzzle parts").

## Spec
A small fixed set of parts, as world tiles or entities whose state is in `g_ow` (saved, hashed, deterministic):
1. **Switch and switch blocks.** Hitting a switch (from below like a ?-block, or with Y) toggles a channel (0-7).
   Switch blocks of that channel turn solid or passable. Reuse SMW's ON/OFF block behavior if it fits; otherwise
   your own tiles.
2. **Door.** It opens while its channel is on. **Locked door:** Up next to it with a key item opens it for good, using
   a generic "stronghold key" item (not story keys 64-70) consumed on use.
3. **Push block.** It moves 1 tile when the player walks into it with nothing behind it, and falls with gravity.
4. **Timed platform.** It appears for N seconds after its channel turns on, then vanishes.
5. **All unbreakable.** Every part counts as castle stone for mining, bombs and raids (081).
6. **Test room.** `SMW_OW_PUZZLEROOM=1` builds a small test room next to the spawn, using 081's box and one of each
   part. Add an `SMW_OW_SCRIPT` value that solves it: hit the switch, pass the door, push the block onto a ledge,
   ride the timed platform, and open the locked door.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. Unit tests cover the part rules (channels, the push block
      against walls, the timer).
- [ ] The script solves the room, and its log shows each step. Frames of each step viewed, never committed.
- [ ] Self-check: 0 mismatches. Online 8/9: 0 "diverged".

## Done and review (Codex via the queue, Claude review, 2026-12-22)
The queue committed 2d342ea, marked UNREVIEWED, gate pass. **Accept.**
- **Script 28 solves `SMW_OW_PUZZLEROOM=1`:** switch → door passed → block pushed and fallen → platform ridden →
  unlocked with a key → the platform expires.
- **Checks:**
  - 38 tests pass.
  - Self-checks, including forced two zones: 0 mismatches.
  - Online to 3,600: 0 divergences.
- **My frame (460):** Mario on the timed platform inside the castle-stone test room, with the switch blocks beside
  him.
- **Branch chain:** 080 → 081 → 083 is not merged into `ow/int-1222` yet.
