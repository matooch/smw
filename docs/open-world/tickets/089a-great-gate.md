# 089a — Bowser's castle: the way down, the great gate and Larry

Phase: 7 · Depends on: 087f, 084i · Branch: ow/089a-great-gate (from ow/int-1222) · Status: done, merged as 5d0132f · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 1-4 and 8, [SCRIPT.md](../SCRIPT.md) sections 5 and 8, [BOSSES.md](../BOSSES.md)
section 9, [BALANCE.md](../BALANCE.md) section 6 (last light). Pattern: [087f](087f-magma-citadel-end.md). Next: 089b-d, one per section
of the castle, then the roof (084i) and the ending.

## Steps
1. Reserve the castle: 180 x 30 at rows 468-497, straight below the first village, as three 60 x 30 sections. The file syntax, `build.py`,
   its checker and placement must take it, without moving any stronghold and without touching anything a player of an older world has built
   (say what happens if someone has dug or built there). Sections not drawn yet are shut, solid castle.
2. The apron, reachable by digging down, and the travel pipe that rises beside the village with the seventh key, both ways.
3. The gate: seven keyholes that glow for each key the world holds, its line with fewer than seven, and with seven the countdown, the
   locks turning one after another, and Larry (his room exists: ow_arena.c). Winning opens the castle for good, for everyone, and is
   saved; the banner from SCRIPT section 8. A lantern outside the gate, so a loss costs no long walk.
4. Behind the gate a first shut room that says honestly that it goes on later, and a way out.
5. The last light (139): an accessory, once a day a deadly hit leaves its wearer at 6 HP. Each player gets it once, later joiners too.
   Lava, drowning and pits count as deadly hits only if that can't trap the player: decide and say why.
6. The guide points at the gate with seven keys, and at the castle once Larry is beaten.

## Acceptance
- [ ] A script plays it from the village with seven keys to behind the gate, alone and with a partner online with delay: 0 stuck, 0 diverged.
- [ ] With 0, 3 and 6 keys the gate stays shut and shows the right number. Seeds 1, 2, 3, 5 and 1234.
- [ ] Quit before the gate, in the fight and after it: each loads. An older world loads with its edits. Self-check: 0 mismatches.
- [ ] Last light: used, spent for the day, back the next day; two players; swapped out and in again doesn't refill it.
- [ ] Strongholds 1-7 (43, 74, 84, 95, 114, 136, 155) still pass and stay where they were. Frames of every new place viewed.
