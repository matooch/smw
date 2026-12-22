# 084e — Morton's hall, and the end of the Sunken fort

Phase: 7 · Depends on: 084d, 086b · Branch: ow/084e-morton (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [BOSSES.md](../BOSSES.md) sections 1, 1.9 and 4, [SCRIPT.md](../SCRIPT.md) (Morton's lines, guide, key news),
[STRONGHOLDS.md](../STRONGHOLDS.md) 7 (Stronghold 3), [BALANCE.md](../BALANCE.md) section 6 (tide charm) and 4.4 (HP).

## Steps
1. The stock hall with its two pillars as an arena zone on `src/ow_arena.c`. Keep the hall code general: Ludwig and Roy use
   the same room type later. Don't build them here.
2. Morton as in BOSSES 4: HP in thirds, 30 frames of warning before the drop, 70 frames of opening, thrown tools at half damage
   on the ceiling, landing stuns only players on the ground.
3. The last gate of the Sunken fort leads to him; then the key, the vault room and the tide charm for each player.
4. The tide charm as an accessory: breathe under water, dig and swim there at full speed. Check what water costs today first.
5. The guide points to the Sunken fort after Iggy. News lines and banners as for the others.

## Acceptance
- [ ] A script plays the Sunken fort from the apron to the reward, alone and with a partner online: 0 stuck, 0 diverged.
- [ ] Win, lose and restart, leave, quit inside, one in and one out. Self-check: 0 mismatches. Frames viewed in both views.
- [ ] Iggy (74, 76), Lemmy (70), Bramblebrow (35) and stronghold 1 (43) still pass. The stock campaign's Morton is unchanged.
- [ ] Older worlds load, with all three strongholds where they were.
