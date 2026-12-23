# 089c — Bowser's castle, section II: Machines

Phase: 7 · Depends on: 089b · Branch: ow/089c-castle-machines (from ow/int-1222) · Status: done · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 2-4 and 8 (section II), [BOSSES.md](../BOSSES.md) section 11.5 (Reznor),
[BALANCE.md](../BALANCE.md) sections 4-6. Pattern: [089b](089b-castle-halls.md) and the room files of strongholds 4-6. Next: 089d Climb, then
the roof (084i) and the ending.

## Steps
Part 1, the rooms, committed and tested before part 2:
1. Rooms in place of the "II Machines" shut block of `assets/forts/8-bowsers-castle.txt` (columns 60-119), reached through the great door of
   room 7, which now opens. The section keeps its 60 x 30; rooms may have any size. At most 16 rooms in the whole castle: use at most 5 here,
   so section III keeps 4 or more (say how many it has left). Only parts that exist.
   - **Cloud works:** lifts between crushers.
   - **Dark gallery:** false doors; the lamps are held by plates, so a block must be brought along.
   - **Two teams:** two routes that open each other. One player can do both by leaving blocks on plates.
2. The section's lantern hall like room 7: lantern, supplies for each player, way out, and section III's shut great door with an honest line
   that the climb is not built yet. The line leaves section I.
3. Falls and lava cost what BALANCE says for tier 7. No building, sprinting or cape flight.

Part 2, **Reznor's bridge**, between Two teams and the lantern hall:
4. Reznor from BOSSES 11.5: the wheel, fire, hits from below (or a sword or hammer swung upward), the bridge that breaks after two are gone.
   Built like the other bosses if the stock room doesn't fit rollback, zones and several players; say which and why. Four hits with any
   number of players; with 3-4 the bridge breaks half as fast. It resets when everyone is out, and stays beaten for good, for everyone, in the saved world.
5. Falling through the bridge returns the player to the room's start as in other tier 7 rooms and never traps anyone.
6. Art in 089a's castle look, shaded like the original. Every room and Reznor must read at a glance.

## Acceptance
- [ ] `build.py --check` proves each room can be solved and never leaves anyone stuck, alone and with a partner; `tests/ow_fort_build_test.py`
      refuses broken versions of the new rooms.
- [ ] Scripts play the section from room 7's door to the new lantern alone and with an online partner with delay, on seeds 1, 2, 3, 5 and
      1234: 0 stuck, 0 diverged. One run has real rollbacks (say how many), another loses to Reznor and comes back, alone and online.
- [ ] Reznor beaten with stomps and hits from below only, and with the nova sword; the win rate and hearts lost over several runs of each.
- [ ] Quit and load in each room, in the fight and after it. Worlds saved after 089b load with everything in place. Self-check: 0 mismatches.
- [ ] Strongholds 1-7, script 190 and script 200 still pass. Frames of every room viewed, by one and by two players.

## Result
Done: rooms 8-12, protocol 69, world file 35 (`story.minis` bit 1 = Reznor beaten). Scripts 204-210. Reznor is his own fight in
`src/ow_reznor.c`. Open: from below he looks easy (8 of 8), with a sword hard once the bridge is gone (6 of 10); not played by hand or by four.
