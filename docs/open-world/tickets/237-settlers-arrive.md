# 237 — A village that fills up: they move in

Part of: 204 · Agent: Sonnet · Branch: ow/237-settlers-arrive · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_npc.*, src/ow_haunt.c, src/ow_folk_game.c, src/ow_mode.*, src/ow_zones.c, src/ow_save.*, src/ow_saveio.c, src/coop.c, tests/ow_npc_test.c, tests/ow_haunt_test.c

## Facts
`OwNpcStep` (src/ow_npc.c) works out every frame who is where. A villager who is not there has `state = kNpcGone`. All code that counts or finds villagers already skips kNpcGone.

## Steps
1. `OwSettle settle` in the shared state and the world file (recipe in QWEN.md). Only worlds with rules number 1 or higher (ticket 229) use it; with 0 everybody is there, as now.
2. `OwNpcStep` gets what it needs as a parameter and sets kNpcGone, with `graves = 0`, for homes nobody has moved into yet: in the first village from `settle.here`, in others from `OwSettleDistant`. The first village is
   the one players start at: find how the start picks it (`OwOldStart`, `spawn_x` in src/ow_mode.c).
3. Call `OwSettleMorning` once a day at the place where other morning things happen (`OwTownMorning`, `OwHauntMorning`), by one zone.
4. An empty home that nobody lived in yet is not a death: no grave, not haunted (`OwHauntMorning` looks at `died`, so check that nothing else counts it), and not marked EMPTY on the map.
5. Other code that takes for granted that everybody is there: raids (how many come), best friends (`OwFolkFriend`), invitations to a town, `SMW_OW_SCRIPT` 50-53. Search for uses of `town.count` and check each.
6. On the day they come, the newcomer starts at the village's edge in the morning and walks to their door. If that is not simple with the walking there is, they are simply there; write it down.

## Accept
- [ ] Unit tests. A run over 6 days with `SMW_OW_CLOCK_JUMP`: log "ow settle day 3 home 0 moves in", pictures on day 1 and 6.
- [ ] Rules 0: the same people as before. Scripts 50-53 pass as before. Self-check, solo and two players.
