# 243 — Chambers underground with a reason to cross

Part of: 205 · Agent: Sonnet · Branch: ow/243-deadly-chambers · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "Pockets of underworld need more platforming that has stakes."

## Files
src/ow_chasm.* (or new src/ow_chamber.*), src/ow_village.c, tests

## Steps
1. One chamber in about every 300 columns, at rows 190-400, 26-40 wide and 10-14 high, not within 12 cells of a stronghold, outpost, star well or biome pocket (use the functions there are). Pure function of the seed, like ticket 240.
2. Inside: air; a floor of lava 2 deep or spikes; ledges (`kMatLedge`), stone blocks and one rope (`kMatRope`) to cross; the same limits for jumps as in ticket 242. At both ends a safe step 3 wide.
3. On the far side the reason: a coin block, a vein of 4-6 ore tiles of that depth, or a chest (see how `kMatChest` in caves gets its contents). A tunnel leads to it from the nearest cave or shaft if one is within 24
   columns; else it is found by digging.
4. Only with `OwWorldRules() >= 1`. Water flowing in (ticket 227) may drown it: that is fine.

## Accept
- [ ] Tests: distances, it can be crossed, rules 0 gives the old ground.
- [ ] Pictures of two. Self-check in one.
