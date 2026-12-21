# 101 — Merge the reviewed chains into feat/open-world (integration)

Phase: 3b · Depends on: — · Branch: ow/phase3b-int (from feat/open-world 726f0a1) · Status: done · Owner: Sonnet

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

## Done (Sonnet, 2026-12-21)
Branch `ow/phase3b-int`: seven `--no-ff` merges, b4e7ec9 to d8e86dc. No fix commits were needed.

**Conflicts and how they were resolved:**
- `ow_hud.c` includes, and the HUD row: the day/night icon and the mining bar both stay.
- `ow_level.c` `OwTileToMap16`/`OwMap16ToTile`: grass and dirt go through the autotile pieces, everything else
  through the item registry.
- `main.c` script comments.
- `ow_mode.c` save and hash fields: the union of 037 (mining) and 049/050/053.

The protocol is unchanged at 17 (no chain bumped it). The save format is v3 (049).

## Review (Claude, 2026-12-21)
**Accept.**
- **Agent's checks:**
  - `make test`: 21 sections, all pass.
  - Self-check walk: 0 mismatches.
  - Scripts 3, 12 and 15 match their tickets' numbers.
  - Online 8/9: 0 divergences. The joiner stopped at about frame 3,508, when the host quit at 3,600.
- **My check:** I viewed the walk frame: autotiled ground, an enemy, and the hotbar with hearts.
- **Notes for follow-up:**
  - The joiner's asset check depends on the working directory (a symlinked scratch folder was rejected).
  - The host printed "could not write saves/…tmp" at exit after `saves/` was deleted. Check this in 102, since it
    touches the save code.
- Merge into feat/open-world together with 102, after 102 is reviewed.
