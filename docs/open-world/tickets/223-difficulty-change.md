# 223 — Change the difficulty of a world

Part of: 200 · Agent: Sonnet · Branch: ow/223-difficulty-change · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/start_screen.c, src/ow_worlds.c or src/ow_saveio.c, src/game_menu.c (CRLF), src/main.c (CRLF)

## Steps
1. In the start screen the page for one saved world (`Actions`: PLAY, PLAYERS, HOST ONLINE, RENAME, DELETE) gets a row "DIFFICULTY  NORMAL", changed with left and right like in the page for a new world. The
   chosen value is used when the world starts: see `g_start.difficulty` and `BeginWorld` in src/main.c. Loading the save must not put the old value back; the next save writes the new one.
2. Under the rows, one line says what the chosen one does. Easy: "DEATH COSTS A FEW COINS". Normal: "YOU LEAVE YOUR PACK WHERE YOU FALL". Hard: "YOU LEAVE EVERYTHING, FOR ONE DAY". The same on the page
   for a new world.
3. The game menu (src/game_menu.c) gets the same row when an open world is played alone or with local players. Not online: the state is shared, so there it is not shown. Change `g_ow.satchels.difficulty`
   between frames, at the place where the menu's other settings take effect.

## Accept
- [ ] Pictures of both pages and the menu.
- [ ] A run: start a world on Normal, save, start again with Hard, save: the file says Hard. Show it with the start screen's own list.
- [ ] Rename and delete still work (the row numbers have moved).
