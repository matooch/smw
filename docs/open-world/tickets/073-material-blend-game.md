# 073 — Material blending in the game

Phase: 9 · Depends on: 066 (S9), 070, 071, 074 · Branch: ow/073-material-blend-game · Status: todo · Owner: Sonnet/Claude

## Goal
Bring `blend.js` (TILESET_PIPELINE §3) into the game renderer, on the path S9 picks. Material IDs, mining and
collision are not affected.
Read [TILESET_PIPELINE.md](../TILESET_PIPELINE.md) first (§1 layers, §5 discrepancies, §9 implementer rules).

## Spec
- **Port the blending rule as integer C:**
  - the 4-cell vote, distance weights and two-scale world-coordinate offsets;
  - the per-material priority, the body families and the hard edges (bedrock, constructed);
  - the grass-cap rule and the broken rim shading.
- The transition masks (`transition-masks.bin`) are **inputs to offline compositing**, not graphics. Use them only if
  S9 picks precomputed tiles.
- **Caching:** cache the blended 16×16 pixels per cell, keyed by the 3×3 materials and the world coordinates.
  Invalidate the 3×3 around an edit; bound the cache size.
- **Determinism:** render only; nothing enters `g_ram`, the snapshot or the hash.

## Acceptance
- [ ] The visual regression (074) for 4 coordinates of the seed-1 sample matches the explorer with Blending on,
      within the tolerance 074 sets.
- [ ] Continuous digging for 300 frames stays within the 071 budget.
- [ ] Self-check and online 8/9 pass. A host with blending and a joiner without it stay in sync.
