# 156 — Each biome's own enemies

Phase: 5 · Depends on: 144, 153, 154, 155 · Branch: ow/156-biome-enemy-tables · Status: accepted, merged · Owner: Codex

Tables: [BIOME_SHEETS.md](../BIOME_SHEETS.md) section 1. Rows (HP, damage, coins, drops): [BALANCE.md](../BALANCE.md) section 2.

If your base lacks ticket 144 (`src/ow_pocket.c`) or 153 (`OwSetSpriteBank`), merge nothing: say so and stop.

## Steps
1. One row per sprite for every enemy in BALANCE section 2, then the 16 tables. Pick by `OwDeepBiomeAt` first, then depth layer,
   then surface family. Sprite graphics sets don't limit a table any more: 153 draws each enemy from its own bank.
2. Water enemies appear only in water, in the flooded maze; walkers never in water or lava. Swoopers and Spike Tops start
   on ceilings. Ghosts keep to the ghost cellar.
3. Coins and drops go straight to the player who lands the kill, rolled as BALANCE section 2 says. Skip a drop whose item
   doesn't exist yet.
4. Limits: at most 1 Lakitu alive, none within 60 columns of a village; at most 1 Big Boo.
5. Play each sprite in this window for a minute by script. Leave out any that crashes, leaves the window badly or can't be
   hit, and list it with the reason.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with a test that every table row exists and picks are deterministic.
- [ ] A frame of every biome with its enemies, viewed (`SMW_OW_FINDBIOME`).
- [ ] Self-check 0 mismatches in every biome; online 8/9 to 3,600 and one run in the flooded maze: 0 diverged.
