# 164 — A livelier overworld: stacked hills, things to jump on, scenery

Phase: 3 · Depends on: 144, 155 · Branch: ow/164-lively-overworld (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Owner, 2026-12-22: "add more set dressing and stacked hills throughout. The overworld is currently very boring. should more more
hills and things to jump on. it is mario after all."

Rules to build on: [BIOMES.md](../BIOMES.md) ("Terrain families", "Set dressing patterns", "Terrain rules per biome", "Set-dressing pass").
Today `OwSurface2` is one gentle noise line, `OwDecorate` already computes pipes, floating blocks and coins, and `OwWorldChunk`
uses only its bushes, plants and trunks.

## Steps
1. **Stacked hills.** Overlapping plateaus 3-8 tiles tall and 6-24 wide, 1-3 per screen, a lower one in front of a taller one, as in SMW's
   grassland. Tops you can jump up through and stand on; the hill's body doesn't block walking. Every top is reachable
   with a normal jump from the ground or another top. Decide how the body is drawn and stored; look before inventing: `kMatLedge`, the
   back walls, the autotiler. Bodies must read as behind the player.
2. **Shape per biome.** Each surface family gets its own silhouette from the BIOMES table (forest ledges, mushroom caps on stalks,
   mesas, dunes, snow steps), not one recipe recolored.
3. **Things to jump on and hit.** Use the pipes, floating block rows, coin lines and arcs `OwDecorate` already places. Pipes are
   scenery and platforms, not entrances. Blocks must work: coins come out once per block, and that is saved.
4. **Scenery.** More kinds than bush, plant and tuft, clustered at hill bases and spaced on flats. Forest trees get real crowns (a
   cap is there now as a stopgap). New art is original, drawn in code like 144's, with SMW-like shading: dark outline, 3-4 tones,
   light from the upper left. No ROM graphics.
5. **Rhythm.** Mix busy screens with calm ones so there is room to build. No more than about 2 screens with nothing to climb.

## Must hold
- Pure function of (seed, column, row): same tile whichever chunk is generated first, on every machine.
- Saved edits stay where they are. Villages, outposts, shafts, spawn and respawn points stay clear and reachable; walking left or
  right is never blocked by something a normal jump can't pass.
- Chunk generation no more than about 10% slower (measure before and after).
- Enemies, villagers, raids and trees cut by hand still work on the new ground.
- New material ids go at the end of the list. Say so if a save or protocol number must change.

## Acceptance
- [ ] `make -j8` (no warnings) and all unit tests pass, with new tests for chunk-order independence, reachability of every top over
      several seeds, village and spawn clearance, and the "2 screens" rule.
- [ ] Self-check 0 mismatches on a long walk and in two biomes. Online 8/9: 0 diverged to 3,600.
- [ ] Before and after frames of every surface biome at zoom 100 and 50, viewed and judged as a Mario level, not only as correct.
- [ ] A copy of an existing world loads with its edits in place.
