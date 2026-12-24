# 192 — Selector, talking, doors, music and trees

Phase: feel · Depends on: 190 · Branch: ow/192-feel (from ow/int-1222) · Status: done, merged 2026-12-24 (6089155) · Owner: Opus

The owner's notes of 2026-12-24. World file 43 (reads 42 and 41), online protocol 78.

- **Selector (controller).** Stays put beside the player and swaps sides with them, reach 2; see [CONTROLS.md](../CONTROLS.md). It counts
  from the player's middle column. Placing a block on a tile the player's edge is over moves them clear of it first. Dim corners show
  a tile where the held item does nothing. The mouse is unchanged, with reach 5.
- **A talks** to the villager beside you, on the ground. The left trigger no longer does.
- **Doors.** Y opens and shuts (right click with a mouse). A shut door is solid and saved, and doesn't shut on someone standing in it. An
  enemy at a shut door stops and beats on it: about 10 seconds, 5 for a raider, at once for a charging captain. A home behind a shut door
  isn't hurt in a raid. Villages hang a broken door again by day; in claimed houses and players' towns that is up to the player.
- **Music** from the original game (src/ow_music.c), by landscape, depth, stronghold and day or night, with a fade between. The game's own
  jingles and boss music come first.
- **Trees** in every landscape, on open ground and on hills: about one per 14 to 20 columns, from one per 21 to 36. They take ground that
  small mushrooms and rows of bricks filled: about a fifth fewer brick rows. In older worlds none grows within 3 tiles of anything a
  player changed.

Tests: SMW_OW_PADPLAY in src/ow_input.c plays a controller by frame, also online. `SMW_OW_LOG=1` prints doors and songs.

Not tested: a real controller, the music by ear, 3-4 players.
