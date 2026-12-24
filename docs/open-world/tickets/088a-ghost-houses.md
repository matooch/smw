# 088a — Ghost houses and Big Boo

Phase: 7 · Depends on: 083, 084, 087a, 190 · Branch: ow/088a-ghost-houses (from ow/int-1222) · Status: done, merged 2026-12-24 (da5de75) · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 2-4 and 9, [BOSSES.md](../BOSSES.md) sections 1 and 11.4, [BALANCE.md](../BALANCE.md)
sections 4-6, [BIOMES.md](../BIOMES.md) (ghost house look). Patterns: `assets/forts/5-haunted-manor.txt` and [087a](087a-haunted-manor.md) for the
puzzles, [089c](089c-castle-machines.md) for a mini-boss inside the rooms. The lookout, wreck and cloud nest of section 9 are later tickets.

## Decisions
- **Three houses a world, optional, no key.** They stand on the surface, so they are found by walking, not digging: about 400-700, 1,200-2,000
  and 2,500-4,000 columns from the start, the second on the other side than the first. Three room files, each harder than the last, all with
  the parts of the haunted manor or simpler: lamps, shy and ghost blocks, passages and false doors, order doors, portraits, rings of Boos.
- **40 x 20 cells:** three puzzle rooms, Big Boo's room, a vault with a way out. Same rules as strongholds: no digging, building, sprinting or
  cape flight; torches allowed; a lantern before Big Boo.
- **They look like a house, not like a fort:** a crooked wooden mansion with a roof, lit windows and a porch, seen from far off; inside dark
  boards, brick columns, moonlit windows. The walls may still be castle stone to the rules. At night a few Boos drift around it, and torches
  hold them off as elsewhere.
- **Big Boo guards every house,** a little harder each time: house 1 alone, 2 with a small ring, 3 with a larger one. Beaten for good, per house, for
  everyone. Each house is marked on the map once found, and shown as won.
- **Rewards:** each player who gets to the vault gets the house's own accessory, once: house 1 the lantern (128), 2 the swift shoes (127), 3 the
  miner charm (129). Their effects are in BALANCE section 3 (light radius 5 worn; full run speed in half the time; dig time x 3/4) and must work:
  they are hidden items today. Wisps and supplies beside it. Unhide the recipes of those three.

## Steps
Part 1, houses and rooms, committed and tested before part 2:
1. Room for three more room files. The castle keeps its index 7. Everything stored per stronghold grows; older worlds load. Code that means "the
   strongholds of the story" (keys, hints, the guide, counting wins, `FINDFORT`) must not count houses.
2. Placement on the surface on level ground, or ground the house levels itself: never on a village, a player's town, a stump, a lake or another
   stronghold, and in a world that has edits never where someone built (`OwFortChoose`). A town banner can't claim a house's ground. Same
   place for the same seed. No monsters or trees inside it.
3. Room files with the checker; the house's look outside and inside; the map mark; `tp ghost 1` to `3` in the command prompt, and in its help.
Part 2, Big Boo and the rewards:
4. Big Boo from BOSSES 11.4. Built like Reznor (his own fight) if the stock room doesn't fit rollback, zones and several players; say which.
   Three hits with a **thrown block**, for any number of players. Weapons, tools and fire pass through him. The blocks lie in the room, are picked up, carried and
   thrown with the buttons that do so in the original, and come back so that nobody can run out. The ghost lamp keeps him visible 120 frames longer.
5. A wipe leads back to the lantern and the fight starts over. Leaving, quitting and loading in the fight never locks anyone in or out.
6. The accessories work, and are drawn as items like their neighbors.

## Acceptance
- [ ] `build.py --check` proves each room can be solved and never leaves anyone stuck, alone and with a partner; `tests/ow_fort_build_test.py`
      refuses broken versions of the new rooms.
- [ ] Scripts play each house from the porch to the vault and out, alone and with an online partner with delay, on seeds 1, 2, 3, 5 and 1234:
      0 stuck, 0 diverged; one run with real rollbacks (say how many). One run loses to Big Boo and comes back, alone and online.
- [ ] Big Boo: win rate and hearts lost over several runs per house. Nobody can be left without a block to throw.
- [ ] Placement checked on at least 200 seeds: all three found, distances kept, no overlap with villages, stumps, lakes or strongholds, floor reachable
      by walking and jumping from both sides. Report the numbers.
- [ ] Strongholds stand where they stood, for new and for old worlds. Quit and load in each room, in the fight and after it. Older versions
      load. Self-check: 0 mismatches.
- [ ] Strongholds 1-7 (one script each), scripts 190, 200, 204, 196 and 198 still pass. Frame time beside a house and inside it, against the base.
- [ ] Frames viewed: every room, the house from afar by day and by night, Big Boo in each state, by one and by two players.

## Result
Merged da5de75: world file 38, protocol 73, scripts 218-222 (FINDFORT=9, 10, 11). `src/ow_bigboo.c`. Accessories 127-129 work, recipes visible.
Open: difficulty not tried by hand (a test player that reacts 40 frames late mostly loses); quit and load only in house 1; not played by 3-4; shoes' top speed
wobbles 47-50; torches against the Boos outside not tested; in 29 of 1,800 places a natural step of more than 3 blocks at the lot's edge.
