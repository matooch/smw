# 086d — Lemmy moves into the Cloud tower

Phase: 7 · Depends on: 086c, 084b · Branch: ow/086d-tower-end (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [BOSSES.md](../BOSSES.md) sections 1 and 5, [SCRIPT.md](../SCRIPT.md) (guide, key news, Lemmy), [STRONGHOLDS.md](../STRONGHOLDS.md)
7 (Stronghold 4), [BALANCE.md](../BALANCE.md) section 6 (cloud jar).

## Steps
1. The gate on floor 7 leads to Lemmy's room (084b); after the win the key, the vault room and the reward for each player.
2. The cloud jar as a hotbar tool: a 5-tile cloud bridge thrown into open air for 8 seconds, 10 seconds of cooldown. Solid from above
   only, for every player. Not in strongholds or arenas. World state like the bounce cap.
3. The guide points to the tower after Morton. It can stand thousands of columns away, so his line gives direction and distance,
   and does so for every stronghold.
4. News lines and banners as for the others.

## Acceptance
- [ ] A script plays the tower from the apron to the reward, alone and with a partner online: 0 stuck, 0 diverged.
- [ ] Quit in the fight, after the win and in the vault: each loads. Self-check: 0 mismatches.
- [ ] The jar over a gap, by a second player, and refused where it must be. Frames viewed in both views.
- [ ] Strongholds 1-3 (43, 74, 84) and Lemmy's test room (70-73) still pass.
