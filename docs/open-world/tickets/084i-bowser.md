# 084i — Bowser on the roof

Phase: 7 · Depends on: 084h · Branch: ow/084i-bowser (from ow/int-1222) · Status: done, merged as 61c9725 · Owner: Opus

Design: [BOSSES.md](../BOSSES.md) sections 1 and 10, [SCRIPT.md](../SCRIPT.md) section 9 (his lines; the ending itself is a later ticket),
[S12](../spikes/S12-bosses.md) (what goes wrong with the stock battle outside its own level).

## Steps
1. The stock roof battle as an arena zone: background, palette, car, flames, balls and Mechakoopas drawn right, in one and in four
   players' views. The princess and her picture never appear.
2. The rule stays: only a stunned Mechakoopa thrown at the car does damage. 1/6 of the bar with 1-2 players, 1/9 with 3-4 (three hits a
   phase). Weapons stun Mechakoopas; on the car they clang.
3. Carrying, on foot only: Place picks up a stunned Mechakoopa in reach, Break throws it, upward while aiming up. Works with keyboard and
   mouse, controller, and for every online player. The hotbar item isn't used meanwhile. Written so that Big Boo's blocks can use it.
4. Between phases someone throws food from the roof door: the player's best friend among the villagers, else the guide.
5. All stock endings are caught before player state 11: the car spins away, the fight ends as won, and the players stand on the roof.
6. Only reachable with `SMW_OW_ARENA=bowser`. The castle and the ending come with 089.

## Acceptance
- [ ] Win, lose and restart, leave, quit inside, one in and one out; alone and online with delay: 0 mismatches, 0 diverged. Frames of
      every phase viewed, with 1 and 4 players.
- [ ] Won by a bot on at least 4 of 5 worlds. A bot that stands still, or only strikes the car, can't win.
- [ ] A carrier who dies, leaves or is hit drops the Mechakoopa; two players can't hold the same one.
- [ ] The other bosses (70, 74, 80, 100, 106, Larry 76) still pass. The stock campaign's Bowser battle is unchanged.
