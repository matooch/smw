# 240 — Chasms: where they are

Part of: 205 · Agent: Sonnet · Branch: ow/240-chasm-plan · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "Deep pits that reach some areas in the overworld, and you must jump through the trees to avoid them. If you fall, you die. This is Mario after all."

## Files
new: src/ow_chasm.h, src/ow_chasm.c, tests/ow_chasm_test.c. Pure. Nothing calls it yet.

## Steps
1. The world is cut into regions of 350 columns. Each has at most one chasm: `bool OwChasmIn(uint64_t seed, int region, OwChasm *out)`, and `bool OwChasmAt(uint64_t seed, int x, OwChasm *out)` for the one whose columns
   (with a border of 4) hold x.
2. `OwChasm`: {int left, width; int rim (surface row at the edges); int bottom; uint8 floor (spikes, lava, water); uint8 style (`OwStyleOf`); uint8 hard}. Width 14-22 within 800 columns of column 0, 18-36 farther out
   (`hard`). Depth 20-28 rows below the rim. Three quarters have spikes or lava, a quarter a pool of water 3 deep: that one can be survived.
3. Not where: within 120 columns of the first spawn and of column 0; within 24 of a village, ghost house, stronghold (apron and beanstalk too), star well, shaft mouth or pipe; where the surface at both edges differs by more
   than 4 rows. Use the functions there are: `OwVillageAt`, `OwWellInRegion`, `OwFortSiteAt`, `OwShaftNear`. Read how src/ow_scene.c keeps its distance. Try up to 8 places in a region, else none.
   Careful: those functions must not call the chasm in turn, or it never ends.
4. Inside: walls lean in by up to 2 columns on the way down (hash), so it looks natural.
5. `int OwChasmTile(const OwChasm *c, uint64_t seed, int x, int y)`: -1 when the chasm changes nothing there, else the tile: air, the floor's spikes on top of stone, lava 3 deep, water. Also a way out that kills nobody: a vine or
   ledge steps on one wall from the bottom to the rim (`kMatLedge`, a step every 3 rows).

## Accept
- [ ] Unit tests over 50 seeds and 20,000 columns: distances hold, about one per 350-700 columns, sizes, the same answer for each x of a chasm, and the way out can be climbed with steps of at most 4 rows.
- [ ] Print one chasm of each floor as text in the report.
