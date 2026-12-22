# 128 — Terrain drawing cache (formerly "071b")

Phase: 9 · Depends on: 070b, 104 · Branch: ow/128-terrain-cache · Status: todo · Owner: Codex

## Problem
Path B terrain (070b, `src/ow_terrain_render.c`, called from `src/ow_render.c`) composes every visible cell from its
pack on every frame. That costs about 0.96 ms per frame at 100% zoom and **5.4 ms at 50%** on the Mac: too much for
phones (070b review).

## Spec
1. **Cache.** Keep a cache of composed 16×16 cells, keyed by everything the picture depends on: the material, the
   autotile neighbor mask, the pack/look, the variant hash and the palette. Choose the key from what the composer
   actually reads.
   - Each frame, copy cached cells instead of composing them again. Compose only on a miss.
   - Size: a fixed table (e.g. 4,096 entries, direct-mapped or small LRU). No allocation per frame.
2. **Render only.** The cache must never enter `g_ram`, the snapshot or the hash. Frames must be **byte-identical**
   with and without the cache.
3. **Switch.** `SMW_OW_TERRAIN_CACHE=0` turns it off, for comparisons.
4. **Timing.** Measure as 070b did (`SMW_OW_ZOOM_TIME` or a timer around the terrain pass) at 100%, 66% and 50% zoom,
   walking and digging.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] Frames byte-identical with the cache on and off: compare with `cmp` at 3 frames each, at 100% and 50% zoom,
      during a walk and a dig (script 16).
- [ ] Timing table before and after. Target: 50% zoom under 1.5 ms per frame.
- [ ] Self-check walk: 0 mismatches.
