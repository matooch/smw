# 089d — Bowser's castle, section III: Climb, the roof and the ending

Phase: 7 · Depends on: 089c · Branch: ow/089d-castle-climb (from ow/int-1222) · Status: done · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 2-4 and 8 (section III), [BOSSES.md](../BOSSES.md) section 10,
[SCRIPT.md](../SCRIPT.md) section 9 and the scene rules after it, [BALANCE.md](../BALANCE.md) sections 4-6. Pattern:
[089c](089c-castle-machines.md). Bowser's fight itself exists (084i): this ticket leads to it and away from it.

## Steps
Part 1, the rooms, committed and tested before part 2:
1. Rooms in place of the "III" shut block of `assets/forts/8-bowsers-castle.txt`, through the great door of room 12, which now opens. A room
   mask has 16 bits and 12 are used, so at most 4 rooms (13-16). Only parts that exist.
   - **Lava stair:** every moving part once, above rising lava (90 frames per row).
   - **Seven doors:** seven short stretches, one screen each, one in the manner of each stronghold, in any order. Each lights a torch by
     the last gate. They may share one or two rooms; say how a finished stretch is kept.
   - **Last lantern:** supplies for each player, a window onto the roof, way out, the door to Bowser. The "not built yet" line goes.
2. Falls and lava cost what BALANCE says. No building, sprinting or cape flight.

Part 2, **the roof and the ending**:
3. The last door starts 084i's fight for the party in the lantern room, as the great gate does for Larry. A lost fight leads back there.
4. Winning sets `story.bowser_beaten`, which nothing sets yet, once and for everyone, and gives his reward (BALANCE). It is saved.
5. The ending of SCRIPT 9 in its steps, only for players in the arena, skippable as written there; the world runs on for the others. Then
   everyone in it stands safely in the world with all controls. A disconnect or quit during it must not lose the win.
6. The world afterwards: check that raids, villagers' lines and the pack's goal line, which already read `bowser_beaten`, do what SCRIPT says.
   Friends on the roof and the weekly rematch: only if small; else list them for 089e.
7. The `~` prompt's `boss bowser` (src/ow_console.c) must still work anywhere and must not count as the real win.

## Acceptance
- [ ] `build.py --check` proves each room can be solved and never leaves anyone stuck, alone and with a partner; the fort build test refuses
      broken versions of the new rooms. All unit tests pass.
- [ ] Scripts play from room 12's door to the last lantern alone and with an online partner with delay, on seeds 1, 2, 3, 5 and 1234:
      0 stuck, 0 diverged, with real rollbacks (say how many).
- [ ] From the last lantern: win and see the ending through, win and skip it, lose and come back; alone and online, with one partner outside.
- [ ] Quit and load in each room, during the fight, during the ending and after it. Worlds saved after 089c load. Self-check: 0 mismatches.
- [ ] Strongholds 1-7 and scripts 190, 200 and 204 still pass. Frames of every room and every step of the ending viewed.

## Result
Done: rooms 13-16, the roof, the win, the ending and the trowel (item 140). Protocol 70, world file still 35. Scripts 211-217.
- `story.home_at` holds when the ending set each player down; it isn't saved. Pictures: `src/ow_ending.c`, drawn from code.
- Differs from the design: an orange light in place of the opening roof; skipping also skips the villagers' words and the credits; the
  credits say "PLAYER 1"; the trowel comes to everyone's bag; with a stick the trowel's aim still reaches 5.
- Open: nobody has played it by hand; Bowser's 9 HP for 3-4 players was not played through. Left over: 089e.
