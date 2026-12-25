# 231 — Quests: who trusts whom

Part of: 203 · Agent: Sonnet · Branch: ow/231-quest-state · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_folk.h, src/ow_folk.c, src/ow_quest.*, src/ow_mode.h, src/ow_mode.c, src/ow_zones.c, src/ow_save.*, src/ow_saveio.c, src/coop.c, tests

## Steps
1. `OwFolk` (src/ow_folk.h), the record of a villager, gets `uint8_t tier[4]`: how far each player has come with them, 0-4. It is reset wherever `points` is reset because somebody new moved in. A villager who
   moves to a player's town takes it along (see `Move` in src/ow_town.c). Watch for padding holes. It is written into the world file with the record.
2. Running quests, shared state `OwQuestLog quests`: for each player 4 entries {int32 left; uint8 home, tier, count, used}. They name the villager by village and home. Recipe in QWEN.md for all its places.
3. One new save version for both.
4. Pure functions in src/ow_quest.c with tests: `OwQuestTake` (a free entry or false; never two for one villager and player), `OwQuestFind`, `OwQuestDrop`, `OwQuestDefeat(log, player, sprite, ...)` which raises `count` up to
   the wanted number, and says which entry just became complete.
5. `int OwTrust(...)`: the tier that counts for a player and villager. In worlds with rules number 0 (ticket 229): at least 1 everywhere, so that everybody trades as now. In a town founded by players
   (`OwTownOf`), the founder: at least 1.
6. A villager who dies: drop the quests that name them.

## Accept
- [ ] Unit tests for all of 4 and 5, and the save test: new values come back, an older file gives 0.
- [ ] Self-check runs, solo and two players. Nothing in the game looks different yet.
