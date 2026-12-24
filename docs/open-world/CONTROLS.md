# PC controls and the standalone build

Owner's direction (2026-12-22): PC only for now, with controller and mouse + keyboard. No touch or mobile work. A
standalone build is fine if it helps. Defaults marked ⓓ are proposals the owner can change.

## 1. Controls

**Layout (owner, 2026-12-23):** the Nintendo layout on every controller, by position: bottom B, right A, left Y, top X. The
screen shows the buttons of the controller in use: Xbox, Switch or PlayStation. On screens the right button says yes and the
bottom one goes back.

| Action | Mouse + keyboard | Controller (Nintendo names) |
|---|---|---|
| Move, climb, crouch | **WASD** | Left stick |
| Jump | **Space** | B (bottom) |
| Run | **Shift** (hold) | **Y (left, hold)**, or left stick click to stay running |
| Break or hit | **Left click** | **Right trigger** |
| Place or use the held item, open a chest | **Right click** | **Left trigger** |
| Talk to the villager beside you | Right click or R | **A (right)** |
| Open or shut a door | Right click | **Y (left)** |
| Aim | Mouse pointer | Right stick ⓓ |
| Hotbar | Wheel, 1-8 ⓓ | LB / RB |
| Inventory | E ⓓ | **X (top)** |
| Crafting | C, or Tab from the inventory | LB / RB from the inventory |
| Drop item | Q ⓓ | D-pad down |
| Spin jump | R ⓓ | A (right) |
| Use the worn power-up (fire, cape) | F ⓓ | Right stick click ⓓ |
| Map (when it exists) | M ⓓ | D-pad right ⓓ |
| Zoom | Z ⓓ | D-pad up ⓓ |
| Menu | Esc | Menu |

**Bold** is the owner's choice. The triggers, shoulders and D-pad follow Minecraft Bedrock; the four face
buttons follow Super Mario World.

Sources: [Minecraft Wiki, Controls](https://minecraft.wiki/w/Controls), read through a summary, so check it against the
game before finalizing. Y to run and X for the inventory are the owner's changes of 2026-12-22.

### Rules
- **Mouse.** Clicking acts on the exact block under the pointer, if it is within reach. Reach is 5 tiles from the
  player ⓓ. The outline shows the target, and turns red when it is out of reach or not allowed.
- **Controller** (the owner, 2026-12-24). The selector keeps its place beside the player: one push of the right stick moves
  it one tile, held it repeats, and it stays there when the stick is let go. It starts one tile ahead and swaps sides
  when the player turns: two ahead and one up stays two ahead and one up. Reach is 2 tiles each way.
- **Line of sight** ⓓ: a block fully behind other blocks can't be hit.
- **Weapons** swing toward the pointer's side. Thrown tools fly toward the pointer.
- **Shift only runs.** Today Y both runs and throws fire; the power-up gets its own button.
- **Rebinding** for every action, on both devices. Prompts on screen follow the device last used.
- **Local co-op:** one player has the mouse and keyboard; the others use controllers.

This replaces the X and Y rules in QUESTIONS G1, G1a and G1b, and ticket 043.

### What has to change
- The game sends 12 SNES buttons per player per frame, online and in rollback. The new input adds action bits (break,
  place, power-up, inventory, crafting, drop), a hotbar choice, and an aim given as a tile offset from the player.
- Each PC works out its own aim from its own camera and zoom. Only the offset is sent, so everyone simulates the same
  thing. The simulation checks the reach.
- Online protocol goes from 18 to 19.

| Step | Work | Owner |
|---|---|---|
| I1 | New input record in local play, rollback, online and the self-check | Codex |
| I2 | Edit, tool and place code uses the aim offset; reach and outline | Codex |
| I3 | Mouse and keyboard mapping, wheel and number keys, menus by mouse | Codex |
| I4 | Controller mapping with triggers and right-stick aim | Qwen-sized |
| I5 | Rebinding page and on-screen prompts | Qwen-sized |

## 2. Standalone build

**Recommendation: a separate app from this same repo, not a fork yet.**
- **Separate for players:** its own program, name, icon, window title, data folder, settings and start screen. It opens
  straight into the open world, with none of the SMW campaign menus.
- **Shared for us:** the engine, rollback netcode and ROM extraction stay one copy, so a fix reaches both games.
- **Fork later** if the open world needs an engine change that would break the original game.
- **Still needs the player's own ROM.** Mario's physics, sprites and sounds come from it. A version with no ROM would
  need original characters, enemies, sounds and engine code. That is a different project.

| Step | Work |
|---|---|
| A1 | Second build target with its own name and data folder. Existing worlds are copied over, never moved |
| A2 (built, 159: `--open-world` without a number) | Start screen: continue, new world (name, seed, difficulty), delete with a confirmation, host, join, settings, quit |
| A3 | In-game UI made for PC: mouse-driven inventory, crafting and trading, larger text, tooltips |
| A4 | Windows and macOS packages, including `ow_terrain.dat` (093) |

**Name:** "Super Mario Biome", a working title (QUESTIONS N6). Keep it in one place in the code so it is easy to change.

## Command prompt (built, f790103)

`~` opens it in the open world and pauses the game; Esc or `~` closes it, Up brings back the last command. Commands act for
player 1. Not online: a command would change one player's game only. Fights started this way give no key.

| Command | Does |
|---|---|
| `give torch 20`, `give key 3` | Items by name or part of it. A key counts its boss as beaten |
| `kit nova`, `coins 500`, `keys`, `heal` | A metal's armor and tools, money, all seven keys, full health |
| `spawn goomba 3`, `spawn yoshi`, `boss lemmy` | Enemies, a grown Yoshi, any boss |
| `tp home`, `village`, `outpost`, `fort 3`, `castle`, `desert`, `500`, `500 300` | Travel; `tp` alone lists the places and where you are |
| `time night`, `raid` | Skips forward to that time; a raid on the village you are in |

For tests: `SMW_OW_CONSOLE="400:give torch 20;460:boss lemmy"` runs commands on those frames.
