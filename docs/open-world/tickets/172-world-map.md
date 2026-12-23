# 172 — The world map

Phase: 6 · Depends on: 145, 168 · Branch: ow/172-world-map (from ow/int-1222) · Status: accepted, merged · Owner: Codex

The world is huge and the map button (M, D-pad right) does nothing. Design: [UI.md](../UI.md) (the map row in the tables of pages and
actions), [CONTROLS.md](../CONTROLS.md). Draw it with today's panel, text and focus helpers in `src/ow_hud.c`: the owner hasn't picked
the look of the new UI (158), so keep layout numbers in one place and don't restyle other pages.

## Steps
1. Explored columns: one bit per 32 x 32 chunk that any player's screen has shown, shared by everyone in the world, saved with it, part of
   the snapshot and the hash. Bounded in size: say what happens when it is full, and never lose the area around home.
2. The map page: opens and closes with the map button, Esc or B closes too. The world side-on, one pixel or more per tile, drawn from the
   generator plus edits, only where explored. Pan with stick, arrows or drag; zoom with wheel or shoulder buttons, at least three steps.
3. Marks with a short legend: you, other players, your bed, villages visited, star wells found, strongholds found (and beaten), your
   satchel if you died. One pin of your own per player, shown as an arrow at the screen's edge while the map is closed.
4. The game goes on while the map is open, as with the inventory; that player stands still. It works in every zone and for each local
   player's own view.
5. No drawing spikes: spread the work over frames or cache it. Travel from the map isn't part of this ticket.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for the explored bits: set, save, load, full, older world files load.
- [ ] Self-check and online with two players, each opening the map, pinning and walking on: 0 mismatches, 0 diverged. Protocol 55, world
      file 32.
- [ ] Longest frame with the map open at each zoom against closed, in the report.
- [ ] Frames viewed: surface, deep caves, after a long walk, two players, each zoom, at 100% and 50% world zoom.
