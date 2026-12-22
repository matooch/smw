# 154 — Stations that work, blocks that can be placed, enemy damage by type

Phase: 5 · Depends on: 036-042, 141 · Branch: ow/154-working-stations (from ow/int-1222) · Status: accepted, merged · Owner: Codex

Numbers and reasons: [BALANCE.md](../BALANCE.md) sections 2, 3 and 8.2.

## Today
- Crafting passes `0xff` for stations (`ow_inv.c`, `ow_hud.c`), so everything can be made anywhere.
- Bench, furnace, brick, sand, gravel, clay, mud, snow, ice and coal can't be placed.
- Every enemy contact costs 4 HP. `OwEnemyDef.damage` is unused. Only Goombas and green Koopas keep HP against stomps and
  fireballs.

## Steps
1. **Placeable blocks.** Make all of those placeable, drawn with their pack art, saved, mined back to themselves.
2. **Stations.** A station counts when its block is within 6 tiles of the player. Village benches and furnaces count too.
   Recipes missing a station show its name in the crafting list. Make it easy to add stations 3-5 later.
3. **Contact damage** comes from the enemy's row, then armor. Hazards without a row keep today's value.
4. **HP for every table enemy** against stomps and fireballs, where the sprite's own code allows it. A stomp does 1. Enemies
   that can't be stomped in SMW stay that way. List any that can't be hooked.
5. **Crafting room:** an empty slot has room for a full stack, not 1 item.
6. **`fast_on`:** replace the 64-bit mask with a small group on each block row (soft, wood, stone), so ids of 64 and up
   dig at the right speed. Mining times of existing blocks must not change: compare old and new for every pair in a test.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for station range, crafting room, dig times and damage.
- [ ] A scripted run: craft a bench, place it, make a furnace beside it, fail to make it 10 tiles away.
- [ ] Place, save and reload each new placeable block. Frames viewed.
- [ ] Self-check 0 mismatches; online 8/9 to 3,600: 0 diverged.
