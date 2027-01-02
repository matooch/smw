<img width="1672" height="941" alt="SMW Mania Retro Mountain Panorama" src="https://github.com/user-attachments/assets/bc613022-020e-4f1b-9f96-12f0bb262c23" />


# smw
A reimplementation of Super Mario World.


## About

This is a reverse engineered clone of Super Mario World.

It reimplements all parts of the original game and a bunch of mods added by Lunar Magic. The game is playable from start to end.

You need a copy of the ROM to extract game resources (levels, images). Then once that's done, the ROM is no longer needed.

It uses the PPU and DSP implementation from [LakeSnes](https://github.com/elzo-d/LakeSnes), but with lots of speed optimizations.

## Download and play

Get the launcher for your system from [Releases](https://github.com/matooch/smw/releases/latest): **Super-Mario-Biome-Windows.exe**, **-Mac.zip** (Apple silicon) or **-Linux.tar.gz**. It downloads the game, prepares it with your own ROM of Super Mario World (USA), and offers each new version. You don't need a compiler or Python. It also starts worlds, backs them up, remembers servers and friends, and changes settings.

The programs aren't signed yet, so the system warns you the first time. On Windows choose **More info**, then **Run anyway**. On a Mac open it once, then allow it under **System Settings > Privacy & Security**.

Your ROM stays on your computer. Saves are in the `Super Mario Biome` folder, which the launcher opens for you under **Worlds**. Every push to `main` builds and publishes a new version.

## Building

You can also build it yourself. Easy method on 64-bit Windows (no terminal or big downloads):<br>
(1) Download [Python](https://www.python.org/ftp/python/3.11.4/python-3.11.4-amd64.exe) if you don't have it and install with "Add to PATH" checked<br>
(2) Click the green button "Code > Download ZIP" on the github page and extract the ZIP<br>
(3) Place your USA rom named smw.sfc in that folder<br>
(4) Download [TCC](https://github.com/FitzRoyX/tinycc/releases/download/tcc_20230519/tcc_20230519.zip) and [SDL2](https://github.com/libsdl-org/SDL/releases/download/release-2.28.1/SDL2-devel-2.28.1-VC.zip) and extract each ZIP into the "third-party" subfolder<br>
(5) Double click "extract_assets.bat" in the main dir. This will create smw_assets.dat.<br>
(6) Double-click "run_with_tcc.bat" in the main dir. This will create smw.exe and run it.<br>
(7) Configure with smw.ini in a text editor like notepad++<br>

For other platforms and compilers, see: https://github.com/snesrev/smw/blob/main/BUILDING.md

When running, it runs an emulated version in the background and compares the ram state every frame. If it detects a mismatch, it saves a snapshot in saves/ and displays a counter on screen counting down from 300. Please submit these bug snapshots on discord so that they can be fixed.

## Open world (alpha)

Super Mario World, opened up into a sandbox: pick a seed and the game generates one big world to mine, build, craft and fight in. A town grows around you, and at night things come out. Play alone or with up to 8 players online, 4 on one computer, in split screen; it is in alpha.

Every player needs their own ROM. The [launcher](#download-and-play) prepares the game with it and starts the open world from its **Play** page.

Without the launcher, start it with `./smw --open-world`, or `./smw --open-world 1234` for the world with seed 1234. With no number it opens the title screen, where **BIOME (ALPHA)** on the file menu reaches the same screen.

**NEW WORLD** asks for a name, a seed, a difficulty (Normal, Easy or Hard), the number of players, the world size (Small, Medium or Large), the ground (steps or slopes) and a password. Leave the name or the seed empty for a random one.

| Action | Keyboard | Mouse | Controller |
| ------ | -------- | ----- | ---------- |
| Move | WASD or the arrows | | left stick |
| Jump | Space | | lower button |
| Run | Shift | | left button, hold it |
| Spin jump | R | | right button |
| Talk | R | | right button |
| Use the highlighted object | X | | tap the left button |
| Break or hit | | left click | right trigger |
| Place | V | right click | left trigger |
| Aim | | the pointer, within 5 tiles | right stick |
| Power-up | F | | click the right stick |
| Drop the held item | Q | | down on the D-pad |
| Open the pack | E | | upper button |
| Crafting | C | Tab switches the tabs | the bumpers switch tabs |
| Hotbar slot | 1-8 or the wheel | the wheel | the bumpers |
| Emote wheel | G, then 1-8 | | hold left on the D-pad |
| Map | M | | right on the D-pad |
| Zoom | Z | | up on the D-pad |
| Game menu | Esc | | Menu |
| Back or close | Esc | right click | lower button |

The controller columns are by position, as on a Nintendo pad: lower button jumps, left one runs, right one spin jumps, upper one opens the pack. With a controller and a keyboard at once, the keyboard still works. With fewer controllers than players, player 1 uses the mouse and keyboard.

Playing together: up to 8 players online, up to 4 on one computer. Players join and leave at any time; new ones start beside player 1, returning ones at their saved places. Everyone needs the same version of the game. Set a password on the PASSWORD row to keep strangers out. The rest is in [Local open-world co-op](#local-open-world-co-op) and [Playing over the internet: use Tailscale](#playing-over-the-internet-use-tailscale).

Press `~` for the prompt. The most useful commands:

- `GIVE TORCH 20`, `KIT NOVA`, `COINS 500`, `KEYS`, `HEAL`: things and health.
- `SPAWN GOOMBA 3`, `SPAWN YOSHI`, `BOSS LEMMY`, `RAID`: things to fight.
- `TP HOME`, `TP VILLAGE`, `TP FORT 3`, `TP CASTLE` and `TIME DAY`: where and when.
- `SPAWN`, or `SPAWN P2`: stuck? Back to your bed.
- `PVP ON`, `DIFFICULTY HARD`.
- `EMOTE HI`, `SAY HELLO`, `PLAYERS`: talking online.

The easiest way to give the game to a friend is the launcher. `python3 tools/package.py` makes a zip of your own build, without ROM data.

## Playing over the internet: use Tailscale

[Tailscale](https://tailscale.com) is the preferred way to play online. It puts your computers in one private network, wherever they are. You don't open a port on your router, and the connection is encrypted. The game's own connection is not.

1. Every player installs Tailscale and signs in. The host invites the others to their network, or shares only the computer that hosts.
2. The host starts the game with the address left on **Auto**. The game menu then shows the address for your friends under **On Tailscale**. It starts with `100.`.
3. On a Mac or Linux, friends leave the address on **Auto** and the game looks for the host by itself. In the launcher, they add the address once under **Servers & friends**. On Windows, or if nothing is found, they type the host's `100.` address. The port is 47861.
4. Everyone needs the same version of the game.

Set a password if people you don't play with are in your Tailscale network. A dedicated server works the same way: join with its Tailscale address.

On the same home network you don't need Tailscale. Forwarding TCP port 47861 on your router and giving friends your public IP address should work too, but it hasn't been tested yet. Anyone on the internet can then reach your game, and nothing is encrypted. If you try it, set a password and close the port when you stop playing.

## Experimental online co-op

Two to four players take turns online, each on their own machine. Start builds from the same source revision with matching, unmodified US Super Mario World assets. The asset file must include the ROM, as it does with the default extraction.

From the game directory, open two terminals for a test on one computer. Start the host first, then join from the second terminal.

```sh
./smw --coop-host 127.0.0.1 47861 --players 3
./smw --coop-join 127.0.0.1 47861
./smw --coop-join 127.0.0.1 47861
```

The host is the hub: every other machine connects to it. It waits in a lobby, which shows each player's place as they join, and the game starts on every machine once all the players are in. `--players` sets the party for a host started from the terminal (2 by default); from the game, the host picks the player count and characters on the player select, then **Online** and **Host game**.

On Windows, use `./smw.exe`. On two computers, use the host's IPv4 address on a trusted private network in both commands. Keep the same port in both commands.

On a Mac, iPhone or iPad no address is needed. Host from the game menu with the Address left on **Auto** (or start `./smw --coop-host "" 47861`): the game listens on every network and announces itself with Bonjour. Another Apple device on the same network then shows **X to join** with the host's name on its title and file screens; press X to join without going through the player select. **Join game** under 4 Players on the player select, or the menu's **Join game** with Auto, joins the same game. Friends on the same home network find the game by themselves too, with the Address left on **Auto** (Windows and Linux included; Android still types the host's address). On Windows the program may ask whether it may use the network (allow it on private networks), and that network must allow UDP port 47861 besides TCP.

The host's machine plays the title and file screens as player 1; the player select is skipped, as the host chose the party. The others watch, and each machine takes over when its player's turn comes. The window title shows who is playing. Either machine can run the game locally when it owns the turn. The player whose turn it is pauses the game for both machines by opening the game menu (Esc), and the window title of the other machine says so. The watching player's menu does not pause the game.

The spectator can replay several buffered frames between display updates and can request a fresh checkpoint if it falls behind. Set `SMW_COOP_STATS=1` in the terminal before launching either copy to print simulation and display rates every five seconds.

For Biome online play, run `SMW_COOP_STATS=1 ./biome 2>coop.log` on each computer. The log summarizes five-second intervals and details the first eight gaps of at least 25 ms per interval. Compare frame numbers across players. A hold means the game waited to stay in sync. Replayed frames repeat simulation after late inputs. High rebase time with synchronous chunks points to terrain loading. Actors includes spawn and raid work. Present includes final rendering and display waits. Replay and rebase overlap simulation timing, so avoid adding the columns together.

Online worlds prepare nearby terrain on a background CPU thread. Set `SMW_OW_PREFETCH=0` to compare with synchronous loading. For debugging, `SMW_OW_PREFETCH=2` regenerates each prepared chunk on the main thread to check for differences and will slow down play.

To keep a shared campaign, add `--campaign co-op.campaign` on both computers. Each machine writes its own file at that path. The names can differ. Keep the files on separate local paths if testing on one machine.

Any player can open the next session with `--coop-host`. Everyone uses their existing campaign path, and the game restores the latest saved checkpoint available on any machine. Each player keeps their place when the host changes. Every machine saves at turn handoffs and about every ten seconds during active level play. Gameplay since the latest save may need to be replayed.

With a shared campaign, every game window automatically tries to reconnect when any connection drops: the host opens its lobby again, and play resumes at the latest shared checkpoint once everybody is back, each in their own place. Progress made during the interrupted turn may need to be replayed. Every player needs a build with co-op protocol 17. Campaign files from protocol 11 and earlier cannot be resumed; such a file starts a new campaign. To change the connection host, reopen the game with the roles swapped as described above.

In online simultaneous play (`--simultaneous` with `--coop-host` from the terminal), everyone plays the level together, each machine controlling its own player. Your own input takes effect at once. Every machine runs the whole game; another player's input is guessed until it arrives, and when a guess was wrong the game goes back to that frame and runs again with the real input (rollback), so a remote player can jump a little on screen. The host saves the shared campaign about every ten seconds, but only when something changed: the level, the map, what a player has, or where they are to the nearest screen. The last five checkpoints are kept, about a minute apart (`co-op.campaign`, then `.1` to `.4`). If a session gets stuck, the host can pick **Go back to** on the game menu's **Play** tab to restart everyone from an older one. Every player needs a build with co-op protocol 132. Opening the game menu does not pause simultaneous play. Add `--open-world SEED` to the host's command line to play the generated open world together: a plain `--coop-join` receives the mode and seed from the host.

### Dedicated server

A headless server can coordinate an online Biome open world without a window, audio, or a player seat. It owns the shared world save and up to eight player profiles, and each player reconnects with a persistent credential instead of an address book entry:

```sh
./smw --coop-server 47861 --open-world 1234 --players 4
```

Use a trusted network or VPN. Profile credentials travel over unencrypted TCP. The example uses a ROM-inclusive asset pack. A container image, the mount points for your ROM and asset file, and the persistent save volume are documented in [docs/dedicated-server/DOCKER.md](docs/dedicated-server/DOCKER.md).

### Local open-world co-op

In ordinary offline SMW, choose **BIOME (ALPHA)** below **ERASE DATA** on the file menu to open the same screen as `./smw --open-world`.

Run `./smw --open-world`. Choose **New World**, **Continue**, or a save under **Worlds**. On **Players**, use left/right or the controller's right face button to choose 1–4, check the device assignments, then select **Create and Play** or **Play**. With one fewer controller than players, P1 uses the mouse and keyboard. Plug in any missing controllers before starting. During play, reconnect a controller to resume its waiting seat. To launch directly, use `./smw --open-world 1234 --simultaneous-coop 3` with your seed and player count.

Everyone shares the view while together. When players separate, two players get top and bottom halves. With three, P1 gets the top half and P2 and P3 share the bottom row. Four players get quarters in reading order. Each pane has its own HUD and menus. The mouse works only in P1's pane. New players start beside P1 and returning players resume at their saved positions.

Open a chest to see its eight slots above your full pack. Click a slot to transfer a stack, or use the direction buttons and confirm. **Stack All Similar** (Shift or the controller interaction button) deposits stackable items already present in the chest, including matching hotbar stacks. Excess items stay in your pack.

Aim at a bench, furnace, anvil, cooking pot or charm table and use the interaction button to see only its recipes. Left and right change recipe pages. Use a bed to save your spawn immediately. Close the prompt to stay awake or sleep until night during the day and until dawn at night. You can mine and rebuild village buildings and place stations against their wood walls. Other players' claimed houses remain protected.

The open world has its own controls. Mouse and keyboard: WASD moves, Space jumps, R spin jumps, Shift runs (hold it to carry a shell, let go to throw), the pointer aims within 5 tiles, left click breaks or hits, right click places, talks and opens, X interacts with the highlighted object, the wheel or 1-8 choose the hotbar slot, E is the inventory, C hand crafting (Tab switches between them), F the power-up, Z the zoom, Esc the menu. Controller (SNES positions, with matching button icons in game): left stick moves, tap Y to use the highlighted object, hold Y to run (hold it to carry a shell, let go to throw; clicking the stick keeps running on), B jumps, A spin jumps and talks, the right trigger breaks, the left trigger places, the right stick aims (click it for the power-up), the bumpers choose the slot, X is the inventory (the bumpers then switch between the inventory and crafting tabs), D-pad up the zoom, Menu the menu. With a villager, down + talk or down + right click gives the held item and down + break strikes them (`HurtVillagers = 0` in smw.ini turns that off). In local co-op with fewer controllers than players, player 1 has the mouse and keyboard.

Without a shared campaign, a dropped connection ends the session. A sync error stops play. Share the terminal output when reporting a test failure.

## Local multiplayer

After choosing a file, pick **1 Player** to **4 Players**. One player goes straight into the regular game. For two to four players, choose the connection and play style on the next screen:

- **Local + Alternating** takes turns, one player at a time, as the original two-player game does. With three or four players the turns go player 1, 2, 3, 4. Each player keeps their own lives, power-up, item, coins, score and overworld position, and players out of lives are skipped.
- **Local + Simultaneous** puts everyone in the level together, with a shared lives pool and reserve. See [Simultaneous co-op](#simultaneous-co-op). Players can carry each other: hold Y against a ducking player to pick them up, then let go of Y to throw them forward (Up: throw up, Down: set them down). A rider's Yoshi can also eat a ducking player and spit them out with Y. A thrown player tumbles for a moment and slides to a stop; a carried player jumps to get free.
- **Online + Alternating** and **Online + Simultaneous** open the co-op menu to host or join, as described above.
- **Join Game**, under 4 Players, looks for a game on the network and joins the first one found (Apple systems; elsewhere it opens the co-op menu to type the address). B goes back.

Unavailable combinations are dimmed. Up and Down choose a row, Left and Right change it, and Back returns to the previous screen.

Simultaneous play can also be started directly, which preselects it on the setup screen:

```
./smw --simultaneous-coop 4
```

### Simultaneous co-op

These rules are for the original game, locally and online; the open world has its own.

- A life is lost only when everyone is down: dead or in a bubble at the same time.
- **L** or **R** puts you in a bubble and another player's touch lets you out. You keep your power-up and Yoshi, also when you were bubbled for falling too far off the screen. The view does not zoom out; you can go some way past its edge first.
- A block with a power-up gives one to each player. Everyone enters boss rooms, and any player can press a palace's switch.
- Any player can leave a level at any time: hold **Start** and **Select** together, or press Select while paused. Everyone keeps their power-up and Yoshi for the next level.
- Local play keeps its last five checkpoints as well. Load one with **Load checkpoint** on the game menu's **Play** tab.

Players 1 and 2 use the first two controllers, or `Controls` and `ControlsP2` in `smw.ini`. Players 3 and 4 use `ControlsP3` and `ControlsP4`, or the third and fourth controllers. In alternating play, each player whose own controller is connected plays their turns with it, and only with it. A player without one uses player 1's controller (and their own keys), so with one controller it is passed between turns, as in the original game.

By default the players are Mario, Luigi, blue Toad and yellow Toad: red, green, blue and yellow, as the Yoshis. On the party setup screen press **Select** to pick player 1's character, **Select** again for the next player, and **B** (or A) to change it to the next character nobody else has: Mario, Luigi, blue Toad, yellow Toad or Toadette. Left and Right also move between players; Up, Down, Start or Y go back to the rows. Controls stay with the player whatever character they pick.

Toad, yellow Toad and Toadette are drawn from `assets/coop_characters.dat`; yellow Toad is blue Toad recolored. Without that file nobody can pick, simultaneous players 3 and 4 are recolored Marios, and alternating play is limited to two players. On the overworld map the Toads and Toadette are shown as Mario in their colors, and a short notice names whose turn it is.

Toad and Toadette come from "Expanded SMW Sprites for Mario, Luigi, Toad and Toadette (Part 1: SMW Power-Ups)" by GlacialSiren484 and contributors, on The Spriters Resource. The sheet is free to use with credit. To rebuild the file from the sheet, run `python assets/coop_characters.py <sheet.png> smw_assets.dat assets/coop_characters.dat`.

## Usage and controls

Press **Esc** to open the game menu. Use Tab to switch pages, the arrow keys to navigate, and Enter to select. A controller can open the menu with Guide and switch pages with the shoulder buttons. You can also click tabs and settings.

- **Display** changes scan lines, window resolution, fullscreen, and widescreen framing. The 16:9 and 21:9 views draw extra visible level tiles in stock horizontal stages. The game's background fills space beyond streamed tiles or level edges. The overworld keeps its centered map and original border, surrounded by a parchment backdrop. Stock horizontal levels load ordinary sprites ahead of the wider view under the same rules for all peers. HUD placement keeps the counters in their classic position or moves them toward the edges.
- **Input** changes player one's keyboard bindings and the controller buttons. Pick a control and press a key or a pad button for it. A pad button applies to every controller, each for its own player. Picking a button another control already uses swaps the two. Display, speed, and binding preferences are stored in `smw-menu.cfg`.

The window icon is Mario from the game's graphics. To use your own picture, put a PNG named `smw-icon.png` (256x256 works well) next to `smw.ini`.
- **Play** selects offline game speed and saves or loads local snapshots. In local simultaneous co-op it saves and loads checkpoints instead. In online co-op, it shows the saved frame and offers a manual checkpoint during your active level turn. Wait for the saved frame to advance before relying on the new save.
- **Co-op** hosts, joins, or disconnects over TCP. The address is Auto unless you enter one: a host listens on every network, and Join takes the game found on the network (Apple systems). Enter the port and your local campaign path. Use different paths on each process when testing on one computer.
- **About** shows the build version and co-op protocol.

The game supports snapshots. The joypad input history is also saved in the snapshot. It's thus possible to replay a playthrough in turbo mode to verify that the game behaves correctly.

| Button | Key         |
| ------ | ----------- |
| Up     | W           |
| Down   | S           |
| Left   | A           |
| Right  | D           |
| Start  | Enter       |
| Select | Right shift |
| A      | Right arrow |
| B      | Down arrow  |
| X      | Up arrow    |
| Y      | Left arrow  |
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
