# 119 — Coin blocks placed by generation (villages and caves)

Phase: villages · Depends on: 109b, 110 · Branch: ow/119-coin-blocks-gen (from ow/int-1221b) · Status: done · Owner: Codex

## Goal
Hittable coin ?-blocks appear in the world as real world tiles, so they are saved. A hit block becomes a used
(brown) block, and that change is saved as an edit.

## Today
`SMW_OW_COINBLOCK` (in `src/ow_level.c` `OwLoadWindow`) writes Map16 0x124 (a single-coin ? block) into the table
for debugging only. It has no material id, so it can't be saved.

## Steps
1. **Two new tiles.** Add `OwTile` / material values `kOwCoinBlock` and `kOwUsedBlock`, at the next free ids (see
   `src/ow_items.c` / `ow_items.h` and the gen2 material list).
   - `OwTileToMap16(kOwCoinBlock)` = 0x124. `OwMap16ToTile(0x124)` = `kOwCoinBlock`.
   - The used block maps both ways to the stock used-block Map16 that SMW turns a ? block into after a hit. Find it
     by hitting the debug block and reading the table, or in the stock code.
   - Both are solid, and both are unminable (hardness 0), like bedrock.
2. **Generation.** In the village pass (`src/ow_village.c`), place 1-3 coin blocks per village, 4 rows above the
   village floor, between houses. Place them deterministically from (seed, village left). Also place rare single
   blocks in large caves (`src/ow_gen2.c` or the decor pass): about 1 per 200 cave columns, 3 rows above a cave
   floor.
3. **Debug.** Keep `SMW_OW_COINBLOCK` working.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. Extend `tests/ow_village_test.c` so villages have 1-3 coin
      blocks, deterministically.
- [ ] With `SMW_OW_FINDVILLAGE=1`, a frame shows coin blocks in a village (viewed, never committed).
- [ ] Hit one (script or walk). The HUD coin count goes up, and after save and reload the block is still used.
- [ ] Self-check walk through a village: 0 mismatches.

## Follow-ups
- **2026-12-22: Qwen failed twice.** Each attempt hit the 90-minute time limit with no commits. Moved to the Codex
  overnight queue, on `ow/int-1221b`.

## Done and review (Codex via the overnight queue, Claude review, 2026-12-22)
The queue committed e8b3840, marked UNREVIEWED, gate pass. **Accept.**
- **Rarity:** 71 villages checked across 3 seeds. Cave blocks come about 1 per 194 eligible columns.
- **Hit and reload:** a hit takes the HUD from 0 to 1, and the brown used block survives a reload.
- **Checks:** self-check: 0 mismatches. World check: 0 differing tiles.
- **My frame (walk-hit):** a used block between two village houses, with the coin count at 1.
