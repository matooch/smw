# 025 — Per-player HP: pure rules and state

Phase: 3 · Depends on: 022 · Branch: ow/025-hp-state · Status: todo

## Goal
Each player has HP (max 20, shown later as 10 hearts) and armor. The damage rule is pure, unit-tested code, and the
state is in the rollback snapshot and the hash. Nothing calls it yet (026 does).

## Context
- `OwState g_ow` (`src/ow_mode.h`) holds all open-world state outside g_ram. Every new field must be added to
  `OwSaveLoad` (field by field) and `OwHash` in `src/ow_mode.c`. Look at how `inv` and `dig_cooldown` are done and
  copy that pattern.
- `OwBoot` (`src/ow_mode.c`) runs once at the start of a new world; it is where start values are set.
- Pure modules (no game headers, only `<stdint.h>`/`<stdbool.h>`) with a test in `tests/` are the house pattern:
  see `src/ow_inv.c` + `tests/ow_inv_test.c`, and how the Makefile builds and runs tests (`make test`).

## Files
- create: `src/ow_hp.c`, `src/ow_hp.h`, `tests/ow_hp_test.c`
- edit: `src/ow_mode.h`, `src/ow_mode.c` (field, save/load, hash, boot value), `Makefile` (only to add the test,
  following the other ow tests)
- do not touch: everything else

## Spec
```c
enum { kOwMaxHp = 20, kOwHitDamage = 4 };
typedef struct OwHp { uint8_t hp, armor; } OwHp;   // all uint8, no padding
// Damage after armor, at least 1. Returns true if this hit took hp to 0. hp never goes below 0.
bool OwHpDamage(OwHp *h, int damage);
void OwHpFill(OwHp *h);   // hp = kOwMaxHp
```
- `g_ow.hp[4]` (type `OwHp`). `OwBoot` fills all four before the save loads.

## Acceptance
- [ ] `make -j8` builds with no warnings.
- [ ] `make test` passes, including `ow_hp_test`: 20 hp takes 5 hits of 4; armor 2 makes a 4-hit do 2; armor 9
      makes a 4-hit do 1; damage on 0 hp stays 0 and returns true; fill restores 20.
- [ ] `SMW_OW_SELFCHECK=1 ./smw --open-world 1234` for 20 s in the background, then kill its PID: only
      "ok" lines, no mismatch.

## Out of scope
Calling it from the game (026), drawing (028), saving HP to the save file (029).

## Review (Claude, 2026-12-19)
Qwen, unattended (a75c432, e3ba221). Verdict: **accept.** Pure `OwHpDamage`/`OwHpFill` with tests; `g_ow.hp[4]` is in OwSaveLoad and OwHash; OwBoot fills it before the save loads. Nit: the ow_mode.h comment still says nothing calls it.
