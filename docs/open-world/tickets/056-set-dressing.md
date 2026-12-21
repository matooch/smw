# 056 — Set-dressing pass (pure)

Phase: 9 (3b groundwork) · Depends on: 055 · Branch: ow/056-set-dressing · Status: todo

## Goal
After terrain and materials, a pure pass places decorations by anchor and rule, measured from SMW's own levels
(BIOMES.md, "Set-dressing pass"). This ticket is the logic and its tests only. The game hookup and the graphics come
later.

## Files
- **new:** `src/ow_decor.c`, `src/ow_decor.h`, `tests/ow_decor_test.c`
- **edit:** `tools/ow_preview.c` (draw decorations as coloured dots)
- **do not touch:** game code, `ow_gen2.c` (call it, don't change it)

## Spec
- `enum OwDecor { kDecorNone, kDecorBush, kDecorPlant, kDecorPipe, kDecorQBlock, kDecorTurnBlock, kDecorCoin,
  kDecorTrunk, kDecorColumn, kDecorStalk, kDecorHangPipe, kDecorLava, kDecorWater }`.
- `void OwDecorate(uint64_t seed, int cx, int cy, const uint8_t mat[kOwChunk][kOwChunk], uint8_t out[kOwChunk][kOwChunk])`.
  It reads the biome with `OwBiomeAt`. It must not depend on neighbouring chunks' decorations: anchor tests that
  need neighbours read the material from `OwGenChunk` of the neighbour (pure).
- **Anchors and rules** (table in BIOMES.md):
  - **Ground top:** air directly above a flat top tile, where the left and right tops are the same row. Bushes and
    plants: spacing 6-20 columns, never adjacent, and not on plateaus narrower than 4. Pipes are 2 wide and 2-6
    tall, at most 1 per 2 screens (32 columns).
  - **Float:** a block 4 above flat ground (3-5 allowed), with the 2 rows above it free. Single, or a row of 4-6
    only on flat runs of at least 8. At most 1 per 16-48 columns.
  - **Coin line:** 2, 3 or 5 coins at 3-4 above flat ground, or in an arc over a gap of at least 3.
  - **Span:** trunks in forest (spacing 5-12), columns in ghost cellars (8-16), stalks in grottos. Each fills a whole
    free column from floor to ceiling or canopy.
  - **Ceiling:** a hanging pipe in caves, at most 1 per 16-32 columns.
  - **Fill:** lava or water fills every connected air tile below the pocket's fill row, never a lone column.
- **Path rule:** no decoration blocks a 1-tile-high path (the test walks the floor of each chunk).

## Acceptance
- [ ] No warnings, and `make test` passes. Tests over 500 chunks of seeds 1-3:
  - every decoration respects its anchor (re-checked from the materials);
  - spacing limits hold;
  - floats sit at 3-5, mostly 4 (at least 40%);
  - no blocked path;
  - fills never leave an air tile below the line inside the pocket;
  - determinism.
- [ ] The preview shows decorations (reviewer only).

## Review (Claude, 2026-12-21)
Qwen wrote this over two runs; both hit the time limit with nothing committed. Claude checked and committed the work (see the ow/056-set-dressing branch). Verdict: **accept.**
- **Spec:** `OwDecorate` places each decoration by where it attaches: ground top, float, coin line, span, ceiling and fill. Body tiles carry a flag, and it reads only the neighbours' materials. Pure and integer-only.
- **Tests:** `ow_decor_test` over 500 chunks of seeds 1-3 re-checks every anchor, the spacing, float heights (70-88% at 4), the path rule, fills and determinism. `make test` passes and the build has no warnings.
- **Viewed:** a preview crop of seed 1234 shows bushes, pipes, floating blocks and coin rows on the grass.
- **Nit for the game hookup:** coin rows look dense, about one per 8-10 columns. The spec sets no coin density, so a limit like the floats' 1 per 16-48 columns would match SMW better.
