# 040 — Enemy spawn rules and HP table (pure)

Phase: 4 · Depends on: — · Branch: ow/040-spawn-rules · Status: todo

## Goal
Pure, deterministic rules for which enemy spawns where and when, and how much HP and damage each enemy has. No game
hookup yet.

## Context
- `src/ow_rng.h` (`OwHash3`), pure module + test pattern (`src/ow_inv.c`, `tests/ow_inv_test.c`).
- SMW sprite ids (Phase 4 uses SMW's enemies): Goomba 0x0F, Bob-omb 0x0D, green Koopa 0x04, red Koopa 0x05,
  Buzzy Beetle 0x11, Spiny 0x13, Monty Mole 0x4D, Rex 0xAB, Dry Bones 0x30, Chargin' Chuck 0x91, Thwimp 0x27,
  Swooper 0x2B (verify each against the sprite name list in the repo if one exists, e.g. grep for "Goomba" in `src/`
  or `assets/`, and correct the ids; say what you found).
- Biomes from PLAN 2.2b: plains, forest, desert, snow (surface) and cave (underground, any biome below surface + 8).

## Files
- create: `src/ow_spawn.c`, `src/ow_spawn.h`, `tests/ow_spawn_test.c`
- do not touch: everything else

## Spec
```c
typedef struct OwEnemyDef { uint8_t sprite, hp, damage, weight; } OwEnemyDef;   // weight: relative spawn chance
const OwEnemyDef *OwEnemyTable(int biome, bool underground, int *count);
const OwEnemyDef *OwEnemyBySprite(uint8_t sprite);   // NULL if not an open-world enemy
// One spawn decision per call. Returns a sprite id or 0. Deterministic in all inputs.
//   frame: simulation frame; x, y: candidate world tile; alive: enemies alive now; night: 0/1
uint8_t OwSpawnPick(uint64_t seed, uint32_t frame, int x, int y, int biome, bool underground, int alive, bool night);
```
- Rules: no spawn if `alive >= cap` (cap 4 by day, 6 at night, 6 underground); otherwise a spawn chance of about 1 in
  120 per call by day, 1 in 60 at night/underground, then a weighted pick from the table, all from `OwHash3(seed ^
  frame-mix, x, y)`.
- Tables: plains (Goomba, green Koopa, Rex), forest (Goomba, red Koopa, Monty Mole), desert (Spiny, Bob-omb,
  Buzzy Beetle), snow (Buzzy Beetle, red Koopa, Spiny); underground (Buzzy Beetle, Swooper, Dry Bones, Monty Mole;
  Chuck rare). HP 1-6 and damage 2-8, tougher underground.

## Acceptance
- [ ] No warnings, `make test` passes. Tests: same inputs → same result; cap respected; over 100,000 calls the pick
      frequencies roughly follow the weights (±20%); night spawns more often than day; every table entry is found by
      `OwEnemyBySprite`; underground tables never return surface-only enemies.

## Out of scope
Spawning sprites in the game, enemy HP in the game (later Phase 4 tickets).

## Review (Claude, 2026-12-20)
Qwen (1b5ba01, 2804a3f). Verdict: **accept.** Pure, integer-only spawn picks from `OwHash3`, with caps (4 by day, 6 at night or underground), weighted tables per biome plus a cave table, and HP/damage per enemy. The tests cover determinism, caps, weights, the night rate and the cave table. The sprite ids check against the port's `Spr<id>_` names. Nothing calls it yet; that is 050.
