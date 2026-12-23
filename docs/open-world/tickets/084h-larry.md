# 084h — Larry on the drawbridge

Phase: 7 · Depends on: 084g · Branch: ow/084h-larry (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [BOSSES.md](../BOSSES.md) sections 1, 3 and 9, [SCRIPT.md](../SCRIPT.md) section 8 (his lines), [BALANCE.md](../BALANCE.md) (damage and
the target time of the gate fight).

## Steps
1. Iggy's room as an arena zone, dressed as a drawbridge on two chains. No HP: he must go over the edge three times.
2. The three phases as designed: tilt and balls; the climb back up a chain, more tilt and double balls; one chain breaks, the lean and
   the stomp that tilts the bridge. Every warning can be read, also with four players.
3. Players who fall over the edge: as with Iggy. Three marks instead of the HP bar.
4. Only reachable with `SMW_OW_ARENA=larry`. The gate with seven keyholes comes with 089.

## Acceptance
- [ ] Win, lose and restart, leave, quit inside, one in and one out; alone and online: 0 mismatches, 0 diverged. Frames viewed, with 1 and
      4 players.
- [ ] Won by a bot with stomps and by one with a sword, on at least 4 of 5 worlds each. A bot that stands still can't win.
- [ ] Iggy (76-79, 74) and the other bosses (70, 80, 100, 106) still pass. The stock campaign's Iggy and Larry are unchanged.
