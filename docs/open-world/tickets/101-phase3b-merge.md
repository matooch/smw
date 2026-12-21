# 101 — Merge the reviewed chains into feat/open-world (integration)

Phase: 3b · Depends on: — · Branch: ow/phase3b-int (from feat/open-world 726f0a1) · Status: todo · Owner: Claude/Sonnet

## Goal
One integration branch that holds every accepted gameplay chain, so the deep world (102-104) builds on real items,
mining, autotile and enemies. The integration branch merges into feat/open-world only after review.

## Merge, in this order (each tip contains its chain)
1. `ow/051-hud-nits`: items, mining and hardness, recipes, crafting screen, place-adjacent, selector, HUD nits
   (036-042 and 051). Base d70aaea.
2. `ow/046-autotile-game`: autotile rules and SMW ground pieces in the game (044, 046).
3. `ow/053-enemy-hp`: day/night, spawn rules, spawn hook and enemy HP (049, 040, 050, 053).
4. `ow/056-set-dressing`: generator v2 and its files only (032, 034, 035, 048, 052, 054, 055, 056). Pure files and
   tests, not connected to the game yet.
5. `ow/064-gfx-encode`, `ow/067-material-render-table`, `ow/069-blob-autotile`: pure tooling and tables.

**Not merged:** the spikes (023, 033, 057, 066, 091) and the family chain (058-061). Path B (066) replaces the
families; it lands with 070b.

## Acceptance
- [ ] `make` and `make test` pass. There is one test list in the Makefile, with every `tests/*.c` building.
- [ ] Offline:
  - walk with self-check: 0 mismatches;
  - script 3 (dig and inventory) and script 12 (craft) run;
  - script 15 (stomp HP) works.
- [ ] Online 8/9 to frame 3,600: no "diverged". Protocol and snapshot fields are combined from the chains, with one
      protocol bump.
- [ ] A frame dump of the surface is viewed locally: autotiled ground, enemies spawn, the HUD shows the hotbar.
- [ ] Each conflict and how it was resolved is listed in the report.
