# 228 — Water meets lava, torches and plants

Part of: 202 · Agent: Sonnet · Branch: ow/228-flow-meets · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_flow.*, tests/ow_flow_test.c, src/ow_edit.c

## Steps
1. A neighbour that is lava: it becomes stone (kMatStone) and the water stops there. Add a third callback for it, `harden(x, y)`.
2. A torch, a coin or a plant (`OwFoliage`) in the way counts as empty and pops off: it is dropped or removed in the same way as when a tool breaks it, without a player (`player = -1`).
3. Doors that are shut, beds, chests, furniture, ladders, ropes and blocks hold water. Hills and leaves on the surface (`OwHillBody`, `kMatLeaf`) hold it too.
4. A block placed in water replaces it (check that `OwPlaceTarget` allows it: `OwAirLike` holds liquids). When it is broken again, water comes back through `OwFlowOpen`.
5. Enemies that can't swim are not our concern. Players in new water swim: check.

## Accept
- [ ] Unit tests for 1 and 2 on string maps.
- [ ] Runs: water onto lava, water over a torch, a block placed in water and broken again; with pictures.
- [ ] Self-check.
