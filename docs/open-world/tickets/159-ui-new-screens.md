# 159 — The start screen: continue, new world, delete, host, join

Phase: UI · Depends on: 158, 089d · Branch: ow/159-ui-new-screens (from ow/int-1222, 9a014f0 or later) · Status: done, merged · Owner: Codex (Astra)

Follow `UI.md` (System rows, "A, bottom belt" look) and [CONTROLS.md](../CONTROLS.md) step A2. Today a world only starts from the command line
(`--open-world SEED`), or in the separate `biome` program (161), which silently continues the newest world.

Already there, reuse it: the game menu (`src/game_menu.c`: display, input with rebinding, play, co-op, about), its co-op page and lobby, the
drawing helpers in `src/ui_canvas.h` and `src/ow_hud.c`, `tools/biome.c`'s choice of the newest world, world files in `src/ow_saveio.c`
(folder `saves/ow_SEED`), difficulty in `g_ow.satchels.difficulty` (`SMW_OW_DIFFICULTY`), button names by controller family (`OwPadName`).

## Steps
1. **When it shows:** `smw --open-world` with no number, and `biome` with no arguments. `--open-world SEED` still goes straight in. Without
   `--open-world`, `smw` starts the original game exactly as before.
2. **Main page:** Continue (the newest world: name, day, keys won), Worlds, New world, Join a friend, Settings (opens the existing game menu),
   Quit. No Continue when there is no world.
3. **New world:** name, seed (empty = random; a number or any text, always the same world for the same text), difficulty. A seed whose
   world exists already is refused with a clear line; it never overwrites. The name goes in a small separate file in the world's folder,
   so that the world file's version stays 35; worlds without one are called "World SEED".
4. **Worlds:** newest first, with name, day and difficulty; play, host online, rename, delete. Delete asks once more, and moves the folder to
   `saves/trash/` under a name that isn't taken. It never erases anything. Listing only reads.
5. **Damaged or newer worlds** show what is wrong, can't be opened, and aren't changed.
6. **Online:** hosting a world and joining use the existing co-op code and lobby. When a connection is lost or refused, say so and lead back
   to the start screen; the host's world is saved first.
7. **Save and quit** in the open world returns to the start screen when it was started from there.
8. Mouse, keyboard and controller all work on every page. Nintendo layout by position on every controller (A, right: accept; B, bottom:
   back, as in the game menu), with that controller's own button names. Original art and text only; no Nintendo pictures.

Not in this ticket: new settings, difficulty rules, character looks, music.

## Acceptance
- [ ] `make -j8`, `make biome` (no warnings) and `make test` pass. A unit test covers text to seed, the list order, damaged and newer
      worlds, a taken name in the trash, and that listing changes no file.
- [ ] With simulated events: a new player makes a world, plays, quits to the start screen and continues it, once by mouse, once by keyboard,
      once by controller. Every page viewed in frames, also at 4:3 and wide.
- [ ] Host and join from the screen: online to 3,600 frames, 0 diverged. Lost connection on each side leads back; the world loads after.
- [ ] `--open-world SEED`, the original game and its menu behave as before.
- [ ] Test only with worlds you make in a temporary data folder. Never touch `~/Library/Application Support/SMW`.

## Result
`src/start_screen.c`, `src/ow_worlds.c`; names in `saves/ow_SEED/name.txt`, deleted worlds in `saves/trash/`. World file 35 and protocol 70
unchanged. Changed in review: right button accepts (this ticket had it the wrong way round), a new world is saved at once, the display forgets
the last world's news. Not checked: a real controller, two real computers, Windows.
