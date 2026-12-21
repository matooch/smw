# 071 — Dynamic terrain refresh: mining, placing, window edges

Phase: 9 · Depends on: 070 · Branch: ow/071-terrain-refresh · Status: todo · Owner: Qwen

## Goal
After every dig or place, the cell and its 8 neighbours redraw with the right frame and blend. That includes cells on
window edges, on chunk edges, and after a re-base.
Read [TILESET_PIPELINE.md](../TILESET_PIPELINE.md) first (§1 layers, §5 discrepancies, §9 implementer rules).

## Acceptance
- [ ] A scripted dig along a window edge and across a re-base: the frame before and after matches a fresh load of the
      same edits (`cmp` of two frame dumps).
- [ ] 300 frames of continuous digging and placing: the frame time stays within 10% of plain walking (log it).
- [ ] Self-check: 0 mismatches.
