# 166 — Raids that grow with the keys, and their captain

Phase: 6 · Depends on: 156, 160 · Branch: ow/166-raids-by-keys · Status: accepted, merged · Owner: Codex

Design: [BOSSES.md](../BOSSES.md) 11.6, [BIOME_SHEETS.md](../BIOME_SHEETS.md) (Kingdom, raiders by keys), [BALANCE.md](../BALANCE.md) (HP,
damage and "Raid won"), [SCRIPT.md](../SCRIPT.md) section 7 (banners).

## Steps
1. Raiders come from the table for the number of keys the world has. HP and damage stay those of `OwEnemyBySprite`.
2. The captain as in BOSSES 11.6: green Koopa at 0-1 keys, then the Chuck with banner, horn from 4 and wall charge from 6.
   Warning before each charge, opening after a wall. When he is beaten, each other raider flees with a chance of 1 in 2.
3. The reward per defender, by keys. One more raider for each player beyond the first, within the sprite slots.
4. The dusk and dawn banners. No raid on the first two nights of a world.
5. Villagers still fight and can still die. Raiders break only placeable blocks.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for the tables, the reward and the first two nights.
- [ ] Runs with `SMW_OW_RAID=1` at 0, 3, 5 and 7 keys (`SMW_OW_KEYS`), frames viewed; each raid ends, won or at dawn.
- [ ] Self-check in a raid and online with two players to frame 3600: 0 mismatches, 0 diverged. Protocol goes to 32.
