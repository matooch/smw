# 216 — Each player has their own number of hearts

Part of: 199 · Agent: Sonnet · Branch: ow/216-hearts-max · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "Should start with less health."

## Files
src/ow_hp.h, src/ow_hp.c, tests/ow_hp_test.c, src/ow_save.*, src/ow_saveio.c, src/ow_zones.c, src/ow_farm.c, src/ow_arena.c, src/ow_hud.c, src/main.c, src/coop.c, tests/ow_save_test.c

## Facts
`OwHp` is {hp, armor}. `kOwMaxHp` is 20 (10 hearts, 2 HP each) and is used as everybody's maximum. `g_ow.hp` is per slot, already saved in snapshots, hashed, and moved between slots.

## Steps
1. Add `uint8_t max, pad;` to `OwHp`. `enum { kOwMaxHp = 20, kOwStartHp = 10 }`. `static inline int OwHpMax(const OwHp *h) { return h->max ? h->max : kOwStartHp; }`: 0 means a new player.
2. `OwHpFill` sets `max` to kOwStartHp when it is 0, then `hp = max`.
3. Replace `kOwMaxHp` by the player's maximum in src/main.c, src/ow_arena.c (two places), src/ow_farm.c `OwMealTick`, src/ow_hud.c (`Hearts(..., OwHpMax(..) / 2)`). Search again for
   `kOwMaxHp` and for a plain 20 or 10 that means health. In src/ow_save.c the check becomes `hp > max`.
4. Save `hp_max[4]` per player: a new version (recipe in QWEN.md). In an older file each of the four gets 20, so that players in old worlds keep 10 hearts; also those who join later.
   Copy it wherever `d->hp` is copied: src/ow_zones.c `OwZonesExport`, and where saved hp is put back into `g_ow.hp`.
5. Read docs/open-world/BALANCE.md. A normal hit is 4 HP, so 5 hearts bear two hits and die on the third. Leave the enemies' numbers alone.

## Accept
- [ ] Tests: fill for a new player gives 10, a player with max 20 gets 20, saves both ways, old file 20.
- [ ] Pictures: the hearts row in a new world (5 hearts). Load a copy of an old world: 10 hearts. Copy `~/Library/Application Support/SMW/saves/ow_777` into a run folder's saves; never
      open or change the original.
- [ ] Self-check runs, solo and two players.
