# 088c — Empty homes can become haunted

Phase: 7 · Depends on: 088a, 190 · Branch: ow/088c-haunted-homes (from ow/int-1222) · Status: done, merged 2026-12-24 (537ebac) · Owner: Opus

The owner, 2026-12-24: ghosts could appear at houses that have had no NPCs for 3 nights, with about a 15% chance that a house becomes a ghost house.

## Decisions
- **Which houses:** a village home whose villager died or moved away and was not replaced, and a finished house (`OwHouseCheck`) in a player's town
  that nobody lives in. Never a house a player sleeps in or has claimed, and not houses outside villages and towns: nobody keeps track of those.
- **When:** after the third empty night, one roll of 15% per vacancy, from the seed, the house and the day. A house that passes stays safe until
  someone has lived there and left again.
- **What it is like:** at night its lights burn blue and low, and 2-3 Boos live in it. By day it is quiet, but still looks wrong. They hurt who comes
  in, stay near the house, and break or take nothing. Villagers next door talk about it. The town banner lists it as HAUNTED.
- **Nobody moves in** while it is haunted, in a village either.
- **Clearing it:** beat all its ghosts in one night. They leave wisps, the house is normal again, and in a village everyone who lives there likes
  the helper a little more. Ghosts not beaten by dawn are back the next night.
- It is a small version of a ghost house, with no puzzles and no Big Boo.

## Steps
1. Count empty nights per home and roll. Saved, hashed and the same for all players, also for places nobody is near.
2. The ghosts, the look, the banner's line, one or two lines of talk.
3. Clearing, reward, and people moving in again. A debug switch to make a house haunted at once.

## Acceptance
- [ ] Unit test: over many seeds about 15% of homes empty for three nights are haunted; none before, none with a resident, a player's bed or a claim.
- [ ] Played by script: a home in a village and one in a town become haunted, are cleared, and get someone new. Alone and online with delay: 0 diverged.
- [ ] Quit and load at each stage; older worlds load. Raids on a village with a haunted home still work. Self-check: 0 mismatches.
- [ ] Frames viewed by day and by night.

## Result
Merged 537ebac: world file 40 (39 is refused; it was the other branch's), protocol 75, scripts 240-243, prompt command `haunt`, `SMW_OW_HAUNT=percent`.
`src/ow_haunt.c`, `src/ow_haunt_game.c`. One 15% roll per vacancy. Haunted homes can't be claimed or slept in; the caverns' huts never become haunted.
Fixed on the way: a town did not know a house with a player's bed as theirs, so villagers could move into it.
Open: how often it happens in real play; ghosts drift up to 3 blocks out of the house; cost of the look not measured; not played by 3-4 or in split screen.
