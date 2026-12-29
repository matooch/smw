# 05 — Shared world and player persistence

Phase: 3 · Depends on: 03, 04 · Status: todo

## Goal
Make the dedicated server the durable owner of shared open-world progress and restore each joining profile's last saved position, inventory, health, and other existing per-player state.

## Context
`src/ow_saveio.c` serializes shared world state plus `g_ow.inv[]`, health, and `OwPlayerRecord` values. `src/ow_zones.c` exports zone snapshots and per-player positions. Current seat persistence in `src/coop.c` uses `saves/ow_<seed>/seats.dat`. The server profile credential from brief 04 must map to the saved seat/profile; a username alone must not.

## Files
- edit: `src/ow_saveio.c`, `src/ow_saveio.h`, `src/coop.c`
- edit `src/ow_zones.c` only if a narrow API is necessary
- do not rewrite terrain/world serialization wholesale

## Steps
1. Define how stable server profile IDs map to the existing maximum of `kOwPlayers` saved player records, including profiles that are currently offline.
2. Ensure server startup loads one shared world save and associates saved player records with profiles before admitting gameplay input.
3. Ensure joins restore that profile's last persisted zone/position, inventory, health, and other data already represented in the save format.
4. Ensure only the server writes the authoritative online world save; clients cannot overwrite server state with stale local saves.
5. Save at existing safe checkpoints and on graceful server shutdown. Preserve atomic/corruption-safe file handling used by the save layer.
6. Document that offline player profiles reserve seats in the first version and state what happens when all `kOwPlayers` profile records are occupied.

## Acceptance
- A returning profile resumes its saved location and inventory after server restart.
- Another profile's inventory/location remains unchanged when the first profile rejoins.
- Shared world edits and progression survive server restart.
- Server process does not create or mutate an extra player record for itself.
- `make -j8` succeeds.

## Out of scope
Unlimited player profiles, cross-world migration, cloud backup, and changing gameplay balance.
