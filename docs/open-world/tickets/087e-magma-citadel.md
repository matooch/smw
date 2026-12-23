# 087e — Stronghold 7, Magma citadel: rooms 1-6

Phase: 7 · Depends on: 087c · Branch: ow/087e-magma-citadel (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 2-4, 6 and 7 (Stronghold 7), [BIOME_SHEETS.md](../BIOME_SHEETS.md) (lava cave),
[BALANCE.md](../BALANCE.md) for enemies. Pattern: [087c](087c-ruined-fortress.md).

## Steps
1. New part: the lava level. It starts when a player crosses a marked column (room 6: when the key is taken), rises at the room's rate
   to its top row, and starts over with the room. Touching it costs 4 HP and puts the player back at the room's entrance. In the room file
   syntax, the checker (every room can be done ahead of the lava at walking speed with a margin) and the game.
2. Draw rooms 1-6 in `assets/forts/7-magma-citadel.txt`, 60 x 30, plus the lantern room with a shut gate. Leave a place for the vault.
3. Several players: the lava starts for all in the room. Nobody who comes in late lands in it: once the room has no one ahead of it, it
   drains and starts over. Finished rooms stay finished and dry.
4. Placement in the lava cave with a way in that a player can find and leave again, and its own look. Lava reads as deadly at once; its
   next height is visible before it moves.
5. The gate stays shut until Wendy moves in (next ticket).

## Acceptance
- [ ] A script plays rooms 1-6 alone, 0 stuck; frames of every room viewed. Two players online with delay: 0 diverged. Self-check: 0.
- [ ] Caught by the lava in each room, alone and with a partner who isn't: back at the entrance, the room can still be done.
- [ ] Every part starts over after leaving the room. Block lost in room 5: the room starts over by itself or by leaving.
- [ ] Strongholds 1-6 (43, 74, 84, 95, 114, 130) still play through and stay where they were in older worlds.
