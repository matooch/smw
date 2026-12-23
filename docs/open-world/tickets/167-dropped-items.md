# 167 — Dropping items, and the satchel after death

Phase: 5 · Depends on: 145, 160 · Branch: ow/167-dropped-items · Status: accepted, merged · Owner: Codex

Design: [STORY.md](../STORY.md) 4b (death), [UI.md](../UI.md) (events, death), [CONTROLS.md](../CONTROLS.md) (Drop: Q, D-pad down),
[STRONGHOLDS.md](../STRONGHOLDS.md) 3.3 and [BOSSES.md](../BOSSES.md) 1.3 (where the satchel lies).

## Steps
1. Read what a death costs today and what STORY 4b asks for. List the gap in the report, then build it.
2. A satchel holds what a player lost, for one in-game day, at the place given by the design. Any player can pick it up by
   walking over it; what doesn't fit stays inside. A second death doesn't remove the first satchel.
3. The Drop button drops one of the selected item, held: the whole stack, as a small satchel in front of the player.
4. Satchels are world state: a bounded list, saved, in snapshots and hashes, the same for all zones. When it is full, the oldest dropped
   one goes first and a death satchel last.
5. Original 16x16 art like `assets/art/items.txt`, and a marker at the edge of the screen for your own death satchel nearby.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for saving, older files, expiry and a full bag. No item is ever doubled or lost
      except by the rules.
- [ ] Self-check and online with two players, one dropping and one picking up: 0 mismatches, 0 diverged. World file 24, protocol 33.
- [ ] Frames of a drop, a death and a pick-up viewed.
