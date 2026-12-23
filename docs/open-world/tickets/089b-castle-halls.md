# 089b — Bowser's castle, section I: Halls

Phase: 7 · Depends on: 089a · Branch: ow/089b-castle-halls (from ow/int-1222) · Status: done, merged as 81d95c6 · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 2-4 and 8 (section I), [BALANCE.md](../BALANCE.md) sections 4-6. Pattern:
[089a](089a-great-gate.md) and the room files of strongholds 1-3. Next: 089c Machines, 089d Climb, then the roof (084i) and the ending.

## Steps
1. Rooms in place of the two "I Halls" shut blocks of `assets/forts/8-bowsers-castle.txt` (columns 0-59), reached from the room behind the
   gate, whose inner great door now opens for good once Larry is beaten:
   - **Welcome:** stronghold 1's first room turned round: the switch is behind the door, and the way to it is a gap under a crusher.
   - **Spore shaft:** bounce caps that a beat platform covers half the time. A climb.
   - **Flood gate:** one valve, a raft and a push block. High water floods the lower way out.
   - **Guard post:** a fight with Dry Bones and Bony Beetles, then section I's lantern and a chest of supplies for each player.
   Rooms may be larger or smaller than 20 x 15 if the section keeps its 60 x 30. Only parts that exist; no new part kinds.
2. The section stays finished and its lantern works like the others, for respawn and for the castle pipe: once lit, the pipe below offers a
   short way back to it. Choose the simplest that fits the way-out rules, and say which.
3. The end of section I is the shut great door of section II with the "not built yet" line; the line leaves section I.
4. Lava-layer enemies and falls cost what BALANCE says for tier 7. No building, sprinting or cape flight, as in every stronghold.
5. Art: 089a's castle look. Every room must read at a glance: what can be stood on, what kills, where to go next.

## Acceptance
- [x] `build.py --check` proves each room can be solved and never leaves anyone stuck, alone and with a partner; `tests/ow_fort_build_test.py`
      refuses broken versions of the new rooms.
- [x] Scripts 200-205 play the section from the gate to the lantern alone and with an online partner with delay, on seeds 1, 2, 3, 5 and 1234:
      0 stuck, 0 diverged. Another loses in the guard post and comes back.
- [x] Quit and load in each room. A world saved after 089a (gate open or shut) loads with everything in place. Self-check: 0 mismatches.
- [x] Strongholds 1-7 and script 190 still pass. Frames of every room viewed, by one and by two players.

## Result
Rooms 3-7 of the castle: Welcome, Spore shaft, Flood gate, Guard post, Lantern hall. Two crates in the flood gate instead of one, since a small
player slips past one. The lantern has its own room, so the way back doesn't land among enemies. The way back is the door on the apron: it leads to
the last lit lantern. Not checked: real rollbacks, losing in the guard post online, more than two players. The second hop in the spore shaft is the hardest jump.
