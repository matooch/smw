# 230 — Quests: the table

Part of: 203 · Agent: Sonnet · Branch: ow/230-quest-table · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "A trader won't trust you until you fulfill a quest (like kill 10 Goombas), or give them 10 wood. More advanced villagers require more advanced quests."

## Files
new: src/ow_quest.h, src/ow_quest.c, tests/ow_quest_test.c. Pure. Nothing calls it yet.

## Steps
1. `typedef struct OwQuest { uint8_t kind, what, n; } OwQuest;` kinds: kQuestDefeat (what = the sprite id of the enemy), kQuestBring (what = item), kQuestHouse (n ghost houses cleared), kQuestKeys (n keys).
2. `OwQuest OwQuestFor(uint64_t seed, uint32_t who, int role, int tier)`: what this villager asks for to reach `tier` (1-4). `role` is kNpcTrader, kNpcSmith, kNpcGuide, kNpcInnkeeper (src/ow_npc.h). Two or three
   variants a step, chosen with `OwHash3`.
   - Tier 1: 10 Goombas, 10 wood, 8 stone.
   - Tier 2: 6 copper bars, 8 Koopas, 2 bread.
   - Tier 3: 1 ghost house, 1 key.
   - Tier 4: 3 keys, 2 ghost houses.
   - The smith starts harder: tier 1 already asks for 6 copper bars or 8 Koopas. The guide asks only small things.
   Take sprite ids from `OwEnemyBySprite` (src/ow_spawn.c): "Goomba" and "Koopa" may be several ids. `bool OwQuestCounts(OwQuest q, int sprite)` says whether a defeated enemy counts.
3. `int OwQuestText(OwQuest q, char *out, size_t size)`: "DEFEAT 10 GOOMBAS", "BRING 10 WOOD", "CLEAR A GHOST HOUSE", "WIN 3 KEYS". At most 24 letters. `OwQuestShort(q, have, ...)`: "GOOMBAS 4/10".
4. Never ask for something from farther on than the tier: each item must be made or found with what the tier before opens.

## Accept
- [ ] Unit tests: every role, tier and 200 villagers give a valid quest with items and enemies that exist; both texts fit; the same input gives the same quest.
