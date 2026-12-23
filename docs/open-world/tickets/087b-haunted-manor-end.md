# 087b — Ludwig moves into the Haunted manor

Phase: 7 · Depends on: 087a, 084f, 169 · Branch: ow/087b-manor-end (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [BOSSES.md](../BOSSES.md) (Ludwig), [SCRIPT.md](../SCRIPT.md) (guide, key news, Ludwig), [STRONGHOLDS.md](../STRONGHOLDS.md) 7
(Stronghold 5), [BALANCE.md](../BALANCE.md) section 6 (ghost lamp). Pattern: [086d](086d-cloud-tower-end.md).

## Steps
1. The gate in room 8 leads to Ludwig's room (084f); after the win the key, the vault and the reward for each player.
2. The ghost lamp as an accessory: light radius 10 while worn, shows hidden doors and buried caches near the wearer, ghosts take double
   damage from them. It never counts as light in puzzles (`OwFortLit`): the manor can be visited again wearing it.
3. The guide names the manor with its direction as soon as it is housed (169 has the lines). Banner and news as for the others.
4. Tests for what 087a left open: every part starts over after the room is left, and an online run with rollbacks.

## Acceptance
- [ ] A script plays the manor from the apron to the reward, alone and with a partner online: 0 stuck, 0 diverged.
- [ ] Quit in the fight, after the win and in the vault: each loads. Self-check: 0 mismatches.
- [ ] The lamp worn at night, underground and in the manor's dark rooms, alone and seen by a second player. Frames viewed.
- [ ] Strongholds 1-4 (43, 74, 84, 95) and Ludwig's test room (100-102) still pass.
