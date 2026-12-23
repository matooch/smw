# 087c — Stronghold 6, Ruined fortress: rooms 1-6

Phase: 7 · Depends on: 087b · Branch: ow/087c-ruined-fortress (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 2-4, 6 and 7 (Stronghold 6), [BIOME_SHEETS.md](../BIOME_SHEETS.md) (castle ruins),
[BALANCE.md](../BALANCE.md) for enemies. Pattern: [087a](087a-haunted-manor.md). Name in the game: "Old fortress" (SCRIPT.md).

## Steps
1. New parts: crusher (rests on a push block, leaves a gap), pressure plate (held by a player, enemy or block), a key that starts a timer
   and returns to its chest when it runs out. In the room file syntax, the checker and the game.
2. Draw rooms 1-6 in `assets/forts/6-ruined-fortress.txt`, 60 x 30, plus the lantern room with a shut gate. Leave a place for the vault.
3. Placement in the castle ruins with a way in that a player can find and leave again, and its own look. A crusher warns before it falls:
   shake, dust or a shadow.
4. A crusher hurts as BALANCE says and pushes a player out to a free cell; it never leaves one inside a wall, and never locks a block in
   a place that makes the room unsolvable without leaving it.
5. The gate stays shut until Roy moves in (next ticket). The guide names it without directions until then (169 does this already).

## Acceptance
- [ ] A script plays rooms 1-6 alone, 0 stuck; frames of every room viewed. Two players online with delay: 0 diverged. Self-check: 0.
- [ ] Every part starts over after leaving the room (the test from 087b covers the new parts). One player alone can solve every room, and
      a second one can't make it unsolvable.
- [ ] Strongholds 1-5 (43, 74, 84, 95, 114) still play through and stay where they were in older worlds.
