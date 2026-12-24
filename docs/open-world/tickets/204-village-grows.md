# 204 — The first village fills up over time

Phase: villages · Depends on: 203 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md), then VILLAGES.md

**Owner:** "Where you spawn, if that has an already existing village, it should not be fully established with all the villagers. I think it would
be nice that they come and grow."

## Do
- In worlds with the new rules number (ticket 203), the village where players start has only two people: the guide and one more, who has a
  tier-1 quest. The other houses stand empty, with a dark window and a TO LET sign, and are neither haunted nor counted as deaths (check
  src/ow_haunt.c, graves and the EMPTY marks on the map).
- Newcomers arrive in the morning, one at a time, when there is a reason: the first quest done brings the trader, 3 done the innkeeper,
  tier 2 and a player's bench or furnace nearby the smith, a stronghold's key the last. At the latest one comes every 3 days, so nobody gets
  stuck. Nobody comes the day after a raid that took a life.
- They walk in from the village's edge by day, with a banner "PIP HAS MOVED IN" and a jingle. They have a persona from the seed as now.
- A player can claim an empty house. Then one newcomer fewer comes; the trader and the smith always find a home.
- Villages farther away are fuller the farther they are: half full nearby, full from about 1,500 columns.
- Raids scale with who really lives there. Worlds from before keep all their people.

## Accept
- Unit tests for who is there by day and quests, with claims, a death and an old world.
- A run over 6 days with SMW_OW_CLOCK_JUMP: pictures of the village on day 1, 3 and 6. No house is haunted that never had anyone.
- Self-check, an online pair, and scripts 50-53, 195-198 and 240 as before (they may set the old rules number).
