# 147 — Item icons

Phase: art · Depends on: 146, 155 · Branch: ow/147-item-icons · Status: accepted, merged · Owner: Codex

Read [ART.md](../ART.md) and `assets/art/STYLE.md` first; their rules on reference and copying apply. Items: BALANCE.md
section 8.1.

## Steps
1. An original 16x16 icon for every item, as text pixel maps in `assets/art/`, built into a C table like the villagers.
2. **Families read at a glance:** the five metals share shapes and differ in color and one detail, so they also read without
   color. Ore, bar, tool, armor, food, seed and charm each have their own silhouette.
3. Use them in the hotbar, bag, crafting, trade, chests and held tools. Counts stay readable on top.
4. Contact sheet at 1x and 6x in `/private/tmp/ow147-item-icons/`. List the weakest ten, redraw them, and repeat once.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with a test that every item has an icon and no two are the same.
- [ ] Copy check: 0 matches. No images committed.
- [ ] Frames of each page viewed at 100% and 50% zoom.
