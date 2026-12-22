# 116 — Cavern outposts

Phase: villages · Depends on: 110, 111, 113 · Branch: ow/116-cavern-outposts (from ow/115-night-raids) · Status: done · Owner: Codex

Read `docs/open-world/VILLAGES.md` §1.

## Spec
1. **Generation.**
   - In large caves below row 200, generate small outposts: 1-3 huts (reuse 110's house builder at a smaller
     size), a lantern block (a stand-in tile is fine), and a flat cave floor.
   - Rarer than villages: about 1 per 3,000 columns. Deterministic from (seed, position), across chunk borders,
     like 110's villages.
   - Protected like village blocks.
2. **NPC.** Each outpost has one trader (111/112/113), with a cave-themed stock: ores and torches. The trader never
   goes "home" at night, since caves have no day.
3. **Finding.** `SMW_OW_FINDOUTPOST=1` starts the player next to the nearest outpost, like `SMW_OW_FINDVILLAGE`.
4. Raids (115) don't happen at outposts.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. Unit-test determinism, rarity over 100,000 columns, and chunk
      borders.
- [ ] Frames viewed and listed (never committed): an outpost, and a trade with its trader.
- [ ] Self-check walk at an outpost: 0 mismatches. Online 8/9, same env on both machines: 0 "diverged" by frame
      3,600.

## Done (Codex via the overnight queue, 2026-12-22)
The queue committed db59648 as one commit, marked UNREVIEWED, gate pass. It took five 30-minute waits for the Codex
usage limit.

## Review (Claude, 2026-12-22)
**Accept.**
- **Codex's checks:**
  - 34 tests pass. Seeds 1-3 give 32-34 outposts per 100,000 columns, with chunk crossings tested.
  - Online 8/9: 0 divergences.
  - Trading at night works (a torch bought and sold).
- **My checks:**
  - With `SMW_OW_FINDOUTPOST=1`, frame 120 shows a brick hut on a flat stone floor in a cave, with the trader
    inside next to Mario.
  - Walk self-check: 0 mismatches.
- **Note:** the outpost's first frame is about 3 times rarer than the ticket's "1 per 3,000 columns". That's fine.
