# smw
A reimplementation of Super Mario World.

Our discord server is: https://discord.gg/AJJbJAzNNJ

## About

This is a reverse engineered clone of Super Mario World.

It reimplements all parts of the original game and a bunch of mods added by Lunar Magic. The game is playable from start to end.

You need a copy of the ROM to extract game resources (levels, images). Then once that's done, the ROM is no longer needed.

It uses the PPU and DSP implementation from [LakeSnes](https://github.com/elzo-d/LakeSnes), but with lots of speed optimizations.

## Building

You must self-build for now. Easy method on 64-bit Windows (no terminal or big downloads):<br>
(1) Download [Python](https://www.python.org/ftp/python/3.11.4/python-3.11.4-amd64.exe) if you don't have it and install with "Add to PATH" checked<br>
(2) Click the green button "Code > Download ZIP" on the github page and extract the ZIP<br>
(3) Place your USA rom named smw.sfc in that folder<br>
(4) Download [TCC](https://github.com/FitzRoyX/tinycc/releases/download/tcc_20230519/tcc_20230519.zip) and [SDL2](https://github.com/libsdl-org/SDL/releases/download/release-2.28.1/SDL2-devel-2.28.1-VC.zip) and extract each ZIP into the "third-party" subfolder<br>
(5) Double click "extract_assets.bat" in the main dir. This will create smw_assets.dat.<br>
(6) Double-click "run_with_tcc.bat" in the main dir. This will create smw.exe and run it.<br>
(7) Configure with smw.ini in a text editor like notepad++<br>

For other platforms and compilers, see: https://github.com/snesrev/smw/blob/main/BUILDING.md

When running, it runs an emulated version in the background and compares the ram state every frame. If it detects a mismatch, it saves a snapshot in saves/ and displays a counter on screen counting down from 300. Please submit these bug snapshots on discord so that they can be fixed.

## Experimental online co-op

Start two builds from the same source revision with matching, unmodified US Super Mario World assets. The asset file must include the ROM, as it does with the default extraction.

From the game directory, open two terminals for a test on one computer. Start the host first, then join from the second terminal.

```sh
./smw --coop-host 127.0.0.1 47861
./smw --coop-join 127.0.0.1 47861
```

On Windows, use `./smw.exe`. On two computers, use the host's IPv4 address on a trusted private network in both commands. Keep the same port in both commands.

The host starts at the title screen as Mario. Select **2 Player Game** using the game menu. The other player starts as a spectator and takes over as Luigi when the game switches turns. The window title shows who is playing. Either machine can run the game locally when it owns the turn. The player whose turn it is pauses the game for both machines by opening the game menu (Esc), and the window title of the other machine says so. The watching player's menu does not pause the game.

The spectator can replay several buffered frames between display updates and can request a fresh checkpoint if it falls behind. Set `SMW_COOP_STATS=1` in the terminal before launching either copy to print simulation and display rates every five seconds.

To keep a shared campaign, add `--campaign co-op.campaign` on both computers. Each machine writes its own file at that path. The names can differ. Keep the files on separate local paths if testing on one machine.

Either player can open the next session with `--coop-host`. Both use their existing campaign paths, and the game restores the latest saved checkpoint available on either machine. Each player keeps their Mario or Luigi assignment when the connection host changes. Both computers save at turn handoffs and about every ten seconds during active level play. Gameplay since the latest save may need to be replayed.

With a shared campaign, both game windows automatically try to reconnect after the connection drops. Keep both windows open and restore the connection. The game resumes at the latest shared checkpoint, so progress made during the interrupted turn may need to be replayed. Automatic reconnect uses the same host address and player assignments. Both players need a build with co-op protocol 11. Existing campaign files still work. To change the connection host, reopen the game with the roles swapped as described above.

An earlier host-only campaign can be opened by its original owner using the same path. The other player joins with a new local campaign path and receives their own copy.

Without a shared campaign, a dropped connection ends the session. A sync error stops play. Share the terminal output when reporting a test failure.

## Local multiplayer

After choosing a file, pick **1 Player** to **4 Players**. One player goes straight into the regular game. For two to four players, choose the connection and play style on the next screen:

- **Local + Alternating** takes turns, one player at a time, as the original two-player game does. With three or four players the turns go player 1, 2, 3, 4. Each player keeps their own lives, power-up, item, coins, score and overworld position, and players out of lives are skipped.
- **Local + Simultaneous** puts everyone in the level together, with a shared lives pool and reserve. Players can carry each other: hold Y against a ducking player to pick them up, then let go of Y to throw them forward (Up: throw up, Down: set them down). A rider's Yoshi can also eat a ducking player and spit them out with Y. A thrown player tumbles for a moment and slides to a stop; a carried player jumps to get free.
- **Online + Alternating** (two players) opens the co-op menu to host or join, as described above. Online play for more than two players and online simultaneous play are not available yet; the setup screen says why when you pick them.

Unavailable combinations are dimmed. Up and Down choose a row, Left and Right change it, and Back returns to the previous screen.

Simultaneous play can also be started directly, which preselects it on the setup screen:

```
./smw --simultaneous-coop 4
```

Players 1 and 2 use the first two controllers, or `Controls` and `ControlsP2` in `smw.ini`. Players 3 and 4 use `ControlsP3` and `ControlsP4`, or the third and fourth controllers. In alternating play, each player whose own controller is connected plays their turns with it, and only with it. A player without one uses player 1's controller (and their own keys), so with one controller it is passed between turns, as in the original game.

By default the players are Mario, Luigi, blue Toad and yellow Toad: red, green, blue and yellow, as the Yoshis. On the party setup screen press **Select** to pick player 1's character, **Select** again for the next player, and **B** (or A) to change it to the next character nobody else has: Mario, Luigi, blue Toad, yellow Toad or Toadette. Left and Right also move between players; Up, Down, Start or Y go back to the rows. Controls stay with the player whatever character they pick.

Toad, yellow Toad and Toadette are drawn from `assets/coop_characters.dat`; yellow Toad is blue Toad recolored. Without that file nobody can pick, simultaneous players 3 and 4 are recolored Marios, and alternating play is limited to two players. On the overworld map the Toads and Toadette are shown as Mario in their colors, and a short notice names whose turn it is.

Toad and Toadette come from "Expanded SMW Sprites for Mario, Luigi, Toad and Toadette (Part 1: SMW Power-Ups)" by GlacialSiren484 and contributors, on The Spriters Resource. The sheet is free to use with credit. To rebuild the file from the sheet, run `python assets/coop_characters.py <sheet.png> smw_assets.dat assets/coop_characters.dat`.

## Usage and controls

Press **Esc** to open the game menu. Use Tab to switch pages, the arrow keys to navigate, and Enter to select. A controller can open the menu with Guide and switch pages with the shoulder buttons. You can also click tabs and settings.

- **Display** changes scan lines, window resolution, fullscreen, and widescreen framing. The 16:9 and 21:9 views draw extra visible level tiles in stock horizontal stages. The game's background fills space beyond streamed tiles or level edges. The overworld keeps its centered map and original border, surrounded by a parchment backdrop. Stock horizontal levels load ordinary sprites ahead of the wider view under the same rules for all peers. HUD placement keeps the counters in their classic position or moves them toward the edges.
- **Input** changes player one's keyboard bindings and the controller buttons. Pick a control and press a key or a pad button for it. A pad button applies to every controller, each for its own player. Picking a button another control already uses swaps the two. Display, speed, and binding preferences are stored in `smw-menu.cfg`.

The window icon is Mario from the game's graphics. To use your own picture, put a PNG named `smw-icon.png` (256x256 works well) next to `smw.ini`.
- **Play** selects offline game speed and saves or loads local snapshots. In co-op, it shows the saved frame and offers a manual checkpoint during your active level turn. Wait for the saved frame to advance before relying on the new save.
- **Co-op** hosts, joins, or disconnects over TCP. Enter the host IPv4 address, port, and your local campaign path. Use different paths on each process when testing on one computer.
- **About** shows the build version and co-op protocol.

The game supports snapshots. The joypad input history is also saved in the snapshot. It's thus possible to replay a playthrough in turbo mode to verify that the game behaves correctly.

| Button | Key         |
| ------ | ----------- |
| Up     | Up arrow    |
| Down   | Down arrow  |
| Left   | Left arrow  |
| Right  | Right arrow |
| Start  | Enter       |
| Select | Right shift |
| A      | X           |
| B      | Z           |
| X      | S           |
| Y      | A           |
| L      | C           |
| R      | V           |

The keys can be reconfigured in smw.ini

Additionally, the following commands are available:

| Key | Action                |
| --- | --------------------- |
| Tab | Turbo mode |
| P   | Pause (with dim)                |
| Shift+P   | Pause (without dim)                |
| Ctrl+Up   | Increase window size                |
| Ctrl+Down   | Decrease window size                |
| T   | Toggle replay turbo mode  |
| K   | Clear all input history from the joypad log  |
| L   | Stop replaying a shapshot  |
| R   | Toggle between fast and slow renderer |
| F   | Display renderer performance |
| F1-F10 | Load snapshot      |
| Alt+Enter | Toggle Fullscreen     |
| Shift+F1-F10 | Save snapshot |
| Ctrl+F1-F10 | Replay the snapshot |

## Credits

- Toad and Toadette sprites: "Expanded SMW Sprites for Mario, Luigi, Toad and Toadette (Part 1: SMW Power-Ups)" by [GlacialSiren484](https://www.spriters-resource.com/submitter/GlacialSiren484) and contributors, from The Spriters Resource. Used with credit, as the sheet asks; yellow Toad is a recolor of their Toad.
