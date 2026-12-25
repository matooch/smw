# 242 — Chasms: the way across

Part of: 205 · Agent: Sonnet · Branch: ow/242-chasm-cross · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "You must jump through the trees."

## Files
src/ow_chasm.*, tests/ow_chasm_test.c, src/ow_village.c

## Steps
1. `OwChasmTile` also gives stepping places over the hole, chosen by seed and style: forest and meadow treetops (`kMatLeafTop` over `kMatLeaf`, 3-5 wide, on a trunk of `kMatWood` that stands in the pit), night and grotto giant
   mushrooms (`kMatCap` on `kMatStalk`), desert stone pillars 2-3 wide, snow ice pillars, sky and kingdom floating rows of blocks (`kMatLedge`). Each stands on something or is a kind that floats.
2. Every crossing can be done by small Mario with a run: gaps of at most 5 columns, up at most 4 rows from one place to the next, 3 free rows above each. Near spawn (`hard` is 0): places 4-5 wide, gaps 3-4. Farther: 2-3 wide, gaps
   4-5, heights that vary.
3. A line of coins (`kMatCoin`) over one or two of the jumps, and now and then a coin block over the middle.
4. `bool OwChasmCrossable(seed, chasm)`, in the test only: search from the left rim to the right rim and back over the places to stand, with these limits.

## Accept
- [ ] The test over 50 seeds and all chasms in 20,000 columns: every one can be crossed both ways.
- [ ] Pictures of one crossing of each style. A run where a scripted player crosses one if that can be done with SMW_OW_PADPLAY.
- [ ] Rules 0 still gives the old ground. Self-check.
