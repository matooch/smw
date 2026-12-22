# 086c — Stronghold 4, Cloud tower: floors 1-7

Phase: 7 · Depends on: 086b · Branch: ow/086c-cloud-tower (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 2-4, 6 and 7 (Stronghold 4), [BIOME_SHEETS.md](../BIOME_SHEETS.md) (sky),
[BALANCE.md](../BALANCE.md) for enemies.

## Steps
1. New parts: beat platform and cloud lift, in the room file syntax, the checker and the game.
2. Draw floors 1-7 in `assets/forts/4-cloud-tower.txt`, 30 x 60, upright. Sizes and save bytes must allow the taller sheet.
3. Placement in open sky, with a way up that a player with copper gear and no cape can use, and its own look. It must not
   sit over a village or cover the ground below so that spawns or light break.
4. A fall lands on the floor below, never outside.
5. Floor 7 ends at a gate that stays shut until Lemmy moves in (next ticket). The guide doesn't point here yet.

## Acceptance
- [ ] A script plays floors 1-7 alone, 0 stuck; frames of every floor viewed. Two players online: 0 diverged. Self-check: 0.
- [ ] Every part resets by leaving the room. Nobody can be shut in, crushed or carried through a wall.
- [ ] Strongholds 1-3 still play through (43, 74, 63) and stay where they were in older worlds.
