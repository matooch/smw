# 160 — Villagers with personalities, relationships and permanent death (R1-R3)

Phase: 6 · Depends on: 137, 145, 146 · Branch: ow/160-villager-lives (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [RELATIONSHIPS.md](../RELATIONSHIPS.md) sections 1-3. Lines: [SCRIPT.md](../SCRIPT.md) sections 0, 6 ("By personality", "By
closeness") and 11. Numbers: [BALANCE.md](../BALANCE.md) sections 5.2 (discount, fines) and 5.3.

## Steps
1. **Records (R1).** A saved record only for villagers who were met, hurt, moved or died; everyone else stays a pure function of
   the seed. Fixed-size table in `g_ow`, snapshotted and hashed. Say what happens when it is full; never forget a death.
2. **Personality (R1):** two traits, a liked and a disliked gift, a combat skill, a favorite place, from the seed. No two
   opposite traits. A village has a mix.
3. **Relationship (R2):** 0-100 per player. First talk of the day, gifts (use the held item on them), trading, saving them. Levels
   change lines and prices; the discount replaces the flat resident discount. Friends sometimes give a small gift. Requests,
   jobs and inviting come later.
4. **Lines (R2):** by trait, role and level, from one table, checked for length by a test. Two smiths should sound different.
   The dialogue box shows the villager's name and level. Keep the box's look; UI passes 157-158 restyle it.
5. **Danger (R3):** villagers have HP. Enemies, raiders, bombs, tools and players can hurt them. Brave ones and guards fight, others
   flee home at low HP, timid ones always flee. Use the scared, hurt and swing frames from 146.
6. **Hostile village (R3):** warning, then shops stop, fighters attack and the rest hide, for that player only. Fine or a defended
   raid makes peace, as in BALANCE 5.2.
7. **Death (R3)** is permanent. A small marker by the house; friends mention them; a new villager with a new personality
   moves in after 5 days. No one dies when no player is near.
8. **Host switch** "players can hurt villagers", on by default. An ini or command line setting is enough for now.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass: traits, levels, prices, table full, replacement, save round trip, old saves.
- [ ] Scripts: befriend by gifts and see the price drop; hit once, then twice, see the village turn, pay the fine; a raid that
      kills a villager, then the replacement after 5 days. Frames viewed.
- [ ] Self-check 0 mismatches in each. Online: one player hostile while the other trades, 0 diverged to 3,600.
