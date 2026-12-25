# 236 — A village that fills up: who is there

Part of: 204 · Agent: Sonnet · Branch: ow/236-settlers-rules · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "Where you spawn, if that has an already existing village, it should not be fully established with all the villagers. I think it would be nice that they come and grow."

## Files
new: src/ow_settle.h, src/ow_settle.c, tests/ow_settle_test.c. Pure. Nothing calls it yet.

## Steps
1. State `OwSettle`: {uint32 day of the last arrival; uint8 here (bit per home whose first villager has come); uint8 news (home + 1 of who came last, for a banner); pad}. For the first village only.
2. `int OwSettleStart(int count)`: at the beginning two homes are lived in: the guide's (home 2, role `i % 4`) and home 3, the innkeeper's; in a village of 3 homes homes 2 and 0.
3. `bool OwSettleMorning(OwSettle *s, int count, unsigned claimed, OwSettleWhy why, uint32_t day)`, called once each morning. `why` holds: quests done (a number), whether a bench or furnace of a player is near,
   whether any key was won, whether a villager died the day before. At most one comes a day:
   - trader (home 0): after the first quest done;
   - innkeeper, if not there: after 3 quests;
   - smith (home 1): after 3 quests or a bench or furnace nearby;
   - the rest: after the first key;
   - whoever is next in that order after 3 days without an arrival, so that nobody gets stuck.
   Nobody comes the day after a death. A home claimed by a player is skipped; the trader and smith then take another free home, and keep their role.
4. `int OwSettleDistant(uint64_t seed, int32_t left, int count, int distance)`: a mask of the homes that are lived in from the start in other villages: about half within 500 columns of the first spawn, all from 1,500 on, evenly
   between. Always at least 2, and the trader among them from 800 on.

## Accept
- [ ] Unit tests: day by day with and without quests; claims; a death; a village of 3, 4 and 5 homes; everybody is there after at most 3 days a head; the distance rule.
