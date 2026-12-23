# 170 — Friends fight beside you in raids

Phase: 6 · Depends on: 160, 166 · Branch: ow/170-friends-in-raids · Status: accepted, merged · Owner: Codex

Design: [RELATIONSHIPS.md](../RELATIONSHIPS.md) sections 1-3 and step R4, [BALANCE.md](../BALANCE.md) (raids, villagers). Raids just became
harder with the keys (166), and an undefended village was overrun at every number of keys, also at 0. That is too hard at the start.

## Steps
1. In a raid, close friends of a player who is there come out and fight near that player, whatever their role. Guards and brave
   villagers fight as before, timid ones still never do. Those who fight step back at low HP.
2. Villagers go indoors at the bell and raiders have to break in, so a raid doesn't kill people in the first minute.
3. Tune: at 0-1 keys an undefended village loses at most one villager in a typical raid; at 2-4 keys it should lose two or three; from 5
   keys on it falls without a defender. Change numbers in one table, not in the code around it.
4. A villager saved in a raid likes the defenders more, as the design says.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with a test for who fights.
- [ ] Undefended raids at 0, 3 and 6 keys on five seeds each (`SMW_OW_RAID=1`): a table of villagers lost before and after in the report.
- [ ] A raid with a close friend fighting beside a player, frames viewed. Self-check and online with two players in a raid: 0 mismatches,
      0 diverged. Protocol 45, no world file change.
