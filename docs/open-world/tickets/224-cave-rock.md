# 224 — Which rock is behind a hole

Part of: 201 · Agent: Sonnet · Branch: ow/224-cave-rock · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "Backgrounds in mining/underground need to look more like rock, or similar to the tile it was."

## Files
src/ow_gen2.h, src/ow_gen2.c, tests/ow_gen2_test.c

## Steps
1. New pure function `int OwBackRock(uint64_t seed, int x, int y)`: the plain rock that belongs at a cell, whether or not a cave or shaft was carved there: what `GenRock` gives without ores, caves and shafts.
   - `y < OwSurface2(seed, x)`: kMatAir. Bottom rows: kMatBedrock.
   - In an underground biome (`OwDeepBiomeAt` is not kBiomeIdCount): `OwPocketBody(deep)`.
   - Else `GenBaseMat`, and `GenStonePatch` when that gives kMatStone. Grass counts as dirt. An ore can't come out.
2. Change nothing in what is generated: `GenRock` stays as it is.

## Accept
- [ ] Unit tests over 20 seeds and 2,000 random cells each: where `OwGenChunk` gives dirt, stone, sand, clay, gravel, mud, snow or ice underground (outside biomes), OwBackRock gives the same (grass: dirt). Where
      it gives an ore, OwBackRock gives a rock.
- [ ] The hash of what OwGenChunk generates over 200 chunks is the same before and after your change.
