# 129 — Plants and grass tufts as real world tiles, cut by the cape and the sword

Phase: 5b/9 · Depends on: 056, 121, 124 · Branch: ow/129-plants-as-tiles · Status: done · Owner: Codex

## Problem
`OwDecorate` (056) decides bushes, plants and grass tufts, but they're a local overlay: never stored as world tiles
and never drawn (078 is "later", waiting on art). So the cape (124) and the sword (121) have nothing to cut.

## Spec
1. **World tiles.** Make the small non-colliding decorations real world tiles: grass tuft, small plant, bush (and
   others `OwDecorate` already makes that fit):
   - new material/tile ids, passable, no hardness (break instantly, no drop, or a seed drop ⓓ: say which);
   - placed by the generator in air cells above the surface, from `OwDecorate`'s output, deterministic, across
     chunk borders;
   - saved as edits when cut (the 107 journal).
2. **Art.** Use stand-ins until 078's art arrives: an existing small sprite-like tile or a simple original
   pixel-art tile drawn in code. Nothing ROM-derived is committed. List the stand-ins as follow-ups.
3. **Cutting.**
   - Cape spin: plant tiles within 1 tile in front of and beside Mario become air (124's ticket text).
   - Sword swing (121): plant tiles in `OwToolHitBox` become air.
   - Fireballs (124) don't burn plants (default in TOOLS.md).
4. **Density.** Keep the surface readable: at most about 1 decoration per 3 surface columns. The 056 review said coin
   rows were too dense; leave coins out of this ticket.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. A unit test covers determinism and density over 10,000 columns.
- [ ] Frames viewed and listed (never committed): plants on the surface; after a cape spin and after a sword swing,
      the plants are gone.
- [ ] Self-check walk and a cut script: 0 mismatches. World check: 0 differing tiles. Online 8/9 with the same env:
      0 "diverged".

## Done and review (Codex via the queue, Claude review, 2026-12-22)
The queue committed f738209, marked UNREVIEWED, gate pass. **Accept.**
- **Density:** 16% over 10,000 columns.
- **Cutting:** the sword and the cape both cut plants (script 25), with 0 mismatches and world checks 0. Fireballs
  cut none.
- **My frame:** a tuft and a bush on the surface before the sword cut.
- **Online:** Codex ran only 1,200 frames. My 3,600-frame run on the chain end (131) gave 0 divergences.
