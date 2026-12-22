# 086b — Stronghold 3, Sunken fort: rooms 1-7

Phase: 7 · Depends on: 086a, 144 · Branch: ow/086b-sunken-fort (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 2-4, 6 and 7 (Stronghold 3), [BIOME_SHEETS.md](../BIOME_SHEETS.md) (flooded maze),
[BALANCE.md](../BALANCE.md) for enemies.

## Steps
1. New parts: water level (a valve moves it between two rows, 1 row per 16 frames) and raft, in the room file syntax, the
   checker and the game. Swimming comes from ticket 144.
2. Draw rooms 1-7 in `assets/forts/3-sunken-fort.txt`. No room needs more than 8 seconds underwater.
3. Placement in a flooded maze, by the same rules as Spore keep, with its own look.
4. Room 7 ends at a gate that stays shut until Morton (084e). The guide doesn't point here yet.

## Acceptance
- [ ] A script plays rooms 1-7 alone, 0 stuck; frames of every room viewed. Two players online: 0 diverged. Self-check: 0.
- [ ] Every part resets by leaving the room. Nobody can be shut in, drowned in a wall, or crushed by the raft.
- [ ] Strongholds 1 and 2 still play through (43, 60) and stay where they were in older worlds.
