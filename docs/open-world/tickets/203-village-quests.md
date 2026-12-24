# 203 — Trust is earned: quests for villagers

Phase: villages · Depends on: 200 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md), then RELATIONSHIPS.md, VILLAGES.md, SCRIPT.md

**Owner:** "A trader won't trust you until you fulfill a quest (like kill 10 Goombas), or give them 10 wood. More advanced villagers require more
advanced quests. And fulfilling more elaborate quests, like defeating a ghost house or a castle, unlocks more trading or upgrades."

## Do
1. **Rules number.** The world file gets a rules number (NIGHT.md, hard rule 3). Worlds from before have 0: there every villager already trusts
   the players, and only tiers 2 and up below are new.
2. **Quests**, a pure module (src/ow_quest.c, unit-tested) with a table: kinds are defeat N of an enemy, bring N of an item, clear a ghost
   house, win a stronghold's key. Each villager role has a ladder; seed and villager choose among the variants of a step.

   | Tier | Examples | Opens |
   |---|---|---|
   | 1 | 10 Goombas, 10 wood, 8 stone and 3 torches | Trader: basic goods. Innkeeper: bed. Guide: tips and map marks |
   | 2 | 6 copper bars, 8 Koopas, a meal | Trader: more goods. Smith: the first upgrades |
   | 3 | Clear a ghost house, win a stronghold's key | Better goods, silver upgrades, a discount |
   | 4 | Three keys, a second ghost house | The best goods, gold upgrades, jobs without asking |

   The smith starts at tier 2: harder than the trader. Never ask for something a player can't yet get in that place.
3. **Talking.** Before trust the villager says what they need; talking again shows progress ("GOOMBAS 4/10"). Item quests are handed over in the
   talk with a clear yes. On completion: a sound, thanks in the villager's own manner, the friendship points of a good gift, and what
   is now open. Short lines in the voice of SCRIPT.md.
4. **Tracking.** Up to 4 running quests per player, shown in the pack on a small page or on the map screen. A finished one is marked above the
   villager's head.
5. **Together.** Trust belongs to each player, like friendship. A defeat counts for every player in the zone who has that quest; clearing a
   ghost house or stronghold counts for everyone who took part, also if they did it before being asked.
6. A villager who dies takes their quest along; the one who moves in starts at tier 1. Hostile villages offer none.
7. Villagers of players' own towns trust their founder from the start.

## Accept
- Unit tests: every step of every ladder can be completed in a new world, counting, handing over with too few, saves, old worlds.
- Runs: refuse to trade, do both kinds of tier-1 quest, trade; a stronghold key opens tier 3. Pictures of each talk.
- Self-check and an online pair where both have the same quest.
