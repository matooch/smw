# 131 — Chests in houses, with loot

Phase: villages · Depends on: 110, 113 · Branch: ow/131-house-chests · Status: todo · Owner: Codex

`VILLAGES.md` §4: chests hold loot on generation. Each chest's loot is generated once, and saved when it's opened.

## Spec
1. **Placing.** Add a chest furniture tile. 110's house builder places 0-1 chests per house, about 1 house in 3
   (deterministic). Cavern outposts (116) get one chest per outpost.
2. **Loot.** On first open, roll the loot deterministically from (seed, chest position): 2-4 stacks from a loot
   table (coins, ores, bars, torches, a rare tool or bomb). Store it in a sparse chest table (saved, hashed), keyed
   by world position.
3. **Opening.**
   - Up next to a chest opens a two-column screen (chest and inventory), reusing the 113 or inventory UI: move items
     both ways.
   - Players can also store their own items. Chests in another player's claimed house (114) can't be opened.
4. **Mining.** Mining a chest (inside your own claimed house only, 114's rule) drops its contents into your
   inventory, as far as there's room.
5. **Script.** Add an `SMW_OW_SCRIPT` value: find a chest, open it, take everything, close it, save, reload, and
   check that it's still empty.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. A unit test covers the loot determinism, the table and the save
      round trip.
- [ ] Frames viewed and listed (never committed): a chest in a house, and the chest screen.
- [ ] Self-check: 0 mismatches. Online 8/9 at a village with the same env: 0 "diverged".
