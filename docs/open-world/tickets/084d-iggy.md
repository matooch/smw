# 084d — Iggy's tilting platform, and the end of Spore keep

Phase: 7 · Depends on: 084b, 086a · Branch: ow/084d-iggy (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [BOSSES.md](../BOSSES.md) sections 1, 1.9 and 3, [SCRIPT.md](../SCRIPT.md) (Iggy's lines, guide, key news),
[STRONGHOLDS.md](../STRONGHOLDS.md) 5.9 (vault) and 7, [BALANCE.md](../BALANCE.md) section 6 (bounce cap).

## Steps
1. The stock tilting platform room (Mode 7) as an arena zone, on `src/ow_arena.c`: more than one player on the platform, its
   own load and frame path, HUD and tools, Mode 7 state cleared on the way back.
2. No HP: hits push him downhill, frames by player count as in BOSSES 3. He climbs back once, angrier. The bar shows how
   far he is from the edge. Falling in the lava costs 4 HP and returns the player to the high side.
3. The last gate of Spore keep (`TODO(084d)` in `src/ow_fort_game.c`) leads to him. After the win: the key, the vault
   and its chest with the bounce cap for each player. The way out follows from there to the apron.
4. The bounce cap as an item: placed in the world it throws players like the keep's caps. Not in strongholds or arenas.
5. The guide points to Spore keep after Bramblebrow. News lines and banner as for stronghold 1.

## Acceptance
- [ ] A script plays Spore keep from the apron to the reward, alone and with a partner online: 0 stuck, 0 diverged.
- [ ] Win, lose and restart, leave, quit inside, one in and one out. Self-check: 0 mismatches. The picture is right in both views.
- [ ] Lemmy (70-73), Bramblebrow (34, 35) and stronghold 1 (43) still pass. The stock campaign's Iggy fight is unchanged,
      shown by comparing memory with the base build.
- [ ] Older worlds load, with the keep where it was.
