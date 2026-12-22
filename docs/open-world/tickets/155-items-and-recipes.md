# 155 — The full item list and recipe table

Phase: 5 · Depends on: 154 · Branch: ow/155-items-and-recipes (from 154) · Status: accepted, merged · Owner: Codex

Source of truth: [BALANCE.md](../BALANCE.md) sections 1, 3, 5.3 and 8.

## Steps
1. **Registry.** Add rows for the ids in section 8.1 up to 141, plus 23 WOOD, 31 NOVA ORE and 52-57. Simple original icons
   drawn in code for now (art comes in ticket 147). Items whose behavior doesn't exist yet are inert: they can be carried and
   traded, but not used. Move tiles 64 and 65 (plant, bush), which clash with KEY 1 and KEY 2, and convert old saves.
2. **Recipes.** All of section 3, with the anvil, cook pot and charm table as placeable stations. Hide recipes whose output
   does nothing yet, from one list that later tickets shorten.
3. **Crafting page.** Group by station, with missing inputs greyed out. 83 recipes must be easy to move through.
4. **Tier 5:** nova tools and sword work. Nova ore generates in rows 450-507 and needs a gold pick. Fix the smith's
   upgrade lookup with a next-tier table.
5. **Prices:** 16-bit, with separate sell prices, from section 5.3. Traders stock gear by keys (5.2 rule 3) and don't buy
   common ground. Add the daily purse (rule 2), saved.
6. **Furniture:** door, bed, chest, lamp, roof, back wall, planks, fence, sign and rope can be placed, and drop themselves
   when mined. A placed chest starts empty; refuse to place one when the chest table is full. A placed bed works for sleep
   and respawn. Village copies keep their protection.
7. **Armor:** helm and vest slots, saved, using section 4.2. Nothing is drawn on the character yet.

This is large. Work in the order above and keep the build passing after each step. If time runs out, stop after a
finished step and say which.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests that every recipe's items exist, no recipe profits from
      bought inputs at 15% off, and old saves load with nothing lost.
- [ ] A scripted run from bare hands to a copper pick and armor. Frames of the crafting page and placed furniture viewed.
- [ ] Self-check 0 mismatches; online 8/9 to 3,600: 0 diverged.
