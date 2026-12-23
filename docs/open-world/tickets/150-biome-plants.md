# 150 — Plants for every biome

Phase: 6 · Depends on: 144, 147, 162 · Branch: ow/150-biome-plants · Status: accepted, merged · Owner: Codex

Design: [BIOME_SHEETS.md](../BIOME_SHEETS.md), the "Plants" row of every biome, [ART.md](../ART.md), `assets/art/STYLE.md`. Study the shading of the
original plants in the local atlas (read only, never copy pixels). The owner finds the overworld too empty.

## Steps
1. List in the report which plants of the sheets exist and which are missing. Build the missing ones: original 16x16 pixel maps in
   `assets/art/plants.txt`, encoded like `crops.txt`. 2-3 variants for the common ones. Hanging ones hang from ceilings.
2. The generator places them at the density of the sheets, also underground. Plants never block a way, a door, a village, a
   stronghold or its ways in, a star well or an entrance. Where a player has built or dug, nothing appears.
3. Hitting a plant gives what the sheet says (fiber, berries, spores), once; it stays gone.
4. Bounce caps, spore puffs and other plants that act are drawn only; list them for a later ticket.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for placement over 100 seeds. The time to make a chunk grows by at most 10%.
- [ ] One frame of every biome viewed, by day and with a torch underground, and one at 50% zoom.
- [ ] Self-check and online walk with two players: 0 mismatches, 0 diverged. A copy of an older world loads. Protocol 46.
