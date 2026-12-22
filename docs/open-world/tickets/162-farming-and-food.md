# 162 — Eating, tilling, planting and harvest (F1, F2, F4, F5)

Phase: 6 · Depends on: 155 · Branch: ow/162-farming-and-food (from ow/int-1222 once 155 is merged) · Status: accepted, merged · Owner: Codex

Design: [FARMING.md](../FARMING.md). Numbers: [BALANCE.md](../BALANCE.md) sections 3, 4.1 and 5.4.

## Steps
1. **Eating:** use a held food; 40 frames to eat, then a 300-frame wait; heals and extras from BALANCE. Sleeping fills HP.
2. **Fields:** hoe on grass or dirt makes tilled soil; mud takes spores. Water can. Walking on crops doesn't hurt them.
3. **Growth is worked out from the clock** and the day planted and watered, never counted per frame, so a field far away or in a saved
   world is right when seen again. Fixed or journaled storage; say what happens when it is full.
4. **Crops:** berries, root, grain, glowcap, mushroom, fire flower and ice flower, with BALANCE's days, yield and places.
   Simple original pictures for each stage; art comes in ticket 149.
5. **Wild plants** and seeds as BALANCE 1.3 and 5.4 say. Cook pot recipes work beside the pot.
6. Bombs and raiders break crops. Village fields belong to the village.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass: growth across days, sleep, save and reload, full table.
- [ ] A script plants, waters, sleeps, harvests, cooks and eats. Every stage viewed.
- [ ] Self-check 0 mismatches; online with both players farming one field: 0 diverged to 3,600.
