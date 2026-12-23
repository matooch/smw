# 087a — Stronghold 5, Haunted manor: rooms 1-7

Phase: 7 · Depends on: 086d · Branch: ow/087a-haunted-manor (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 2-4, 6 and 7 (Stronghold 5), [BIOME_SHEETS.md](../BIOME_SHEETS.md) (ghost cellar),
[BALANCE.md](../BALANCE.md) for enemies.

## Steps
1. New parts: false door, lamp, shy block and ghost block, in the room file syntax, the checker and the game.
2. Draw rooms 1-7 in `assets/forts/5-haunted-manor.txt`, 60 x 30, plus the lantern room with a shut gate. Leave a place for the vault.
3. Placement in the ghost cellar with a way in that a player can find and leave again, and its own look. Dark rooms must stay readable:
   the outline of a part that matters is visible without a torch.
4. A light that goes out or on never crushes or shuts in a player who stands in a block's cell.
5. The gate stays shut until Ludwig moves in (next ticket). The guide doesn't point here yet.

## Acceptance
- [ ] A script plays rooms 1-7 alone, 0 stuck; frames of every room viewed, lit and dark. Two players online: 0 diverged. Self-check: 0.
- [ ] Every part resets by leaving the room. A carried torch does not solve or break a lamp puzzle.
- [ ] Strongholds 1-4 still play through (43, 74, 84, 95) and stay where they were in older worlds.
