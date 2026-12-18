# Player setup handoff

The [design board](player-setup-mockups.png) shows a new player-count screen and two treatments for multiplayer setup. Use **A · Classic selector** as the implementation default. **B · Side-by-side choices** shows another way to expose availability. The [original player-select screenshot](original-player-select.png) is the title-menu reference.

![Player count and two multiplayer setup layouts](player-setup-mockups.png)

## Screen 1 · Player count

- Put **1 Player**, **2 Players**, **3 Players**, and **4 Players** in the existing player-select screen after file selection. Keep the title scene, wood border, native menu glyphs, cursor, and confirm and back sounds.
- Update the standing roster as the cursor moves. The order is Mario, Luigi, Toad, and Toadette. Use the same character data and palettes as in gameplay, including the Toad and Toadette assets in [`coop_characters.dat`](../../../assets/coop_characters.dat).
- Confirming **1 Player** follows the regular solo path. Confirming **2–4 Players** opens the second screen. Back follows the original file-selection flow.

## Screen 2 · Multiplayer setup

- Show the chosen count and roster. **Connection** offers **Local / Online**. **Play Style** offers **Alternating / Simultaneous**. Up and Down move between rows and Continue. Left and Right change the focused value. Confirm on Continue. Back returns to the player count with the cursor and setup choices preserved.
- Local launches the selected play mode. Online continues to Host or Join. Reuse the existing two-player online connection and campaign path, including reconnect. Keep the working command-line entry points available.
- Show a brief reason when a combination is unavailable. The four-player mockup shows current support. Once four-player alternating is implemented, make it selectable for local play.

| Players | Connection | Alternating | Simultaneous |
| --- | --- | --- | --- |
| 1 | Solo | Goes directly to the solo game | |
| 2 | Local | Original two-player game | Existing simultaneous co-op |
| 2 | Online | Existing two-peer mode | Future work |
| 3–4 | Local | Proposed extension below | Existing simultaneous co-op |
| 3–4 | Online | Planned, two machines: [online alternating](../online-alternating/README.md) | Future work |

## Proposed four-player alternating rounds

Extend the original alternating game to **one active player at a time**. Use **Mario → Luigi → Toad → Toadette → Mario**. After a stock turn-ending event, hand off at the same overworld transition the original two-player game uses. Skip players who are out of lives. If only one remains, let them continue. A round ends when play has gone once through the remaining roster. Use a brief native-font notice such as **TOAD'S TURN** to make the handoff clear.

Preserve each player's lives, power-up, reserve item, coins, score, Yoshi, and overworld position as the original mode does for Mario and Luigi. Keep shared world progression and save behavior consistent with stock alternating play. Use the existing per-character look for Toad and Toadette in menus, gameplay, and turn indicators. The simultaneous HUD's shared lives, reserve, and rescue bubbles belong to simultaneous play.

Build the turn scheduler around a roster so the same logic can support three players by omitting Toadette. Start with local alternating. A future online version needs a separate design for more than two peers, including turn ownership, checkpoint compatibility, and reconnect.

## Implementation and checks

- [`src/smw_00.c`](../../../src/smw_00.c) contains `GameMode0A_PlayerSelect`, menu tile upload, and the original start sequence. [`src/main.c`](../../../src/main.c) initializes local simultaneous play and the online CLI paths.
- [`src/smw_04.c`](../../../src/smw_04.c) contains `OwProcess05_CheckPlayerSwitch` and `OwProcess07_SwitchingPlayers`. Audit two-player assumptions such as `player_current_character ^ 1` and two-slot state before adding the larger roster. Preserve the original two-player behavior.
- Verify 1–4 player selection, native glyphs and roster sprites, Back/Continue, menu input on keyboard and controller, disabled choices, two-player online Host/Join, and the existing simultaneous launch path. Use loopback for online checks.
- Test four-player local alternating through a complete rotation, with a stock life-loss handoff, a course clear, a player out of lives, and a single remaining player. Check distinct positions and inventories after returning to an earlier player. Confirm shared unlocks and existing saves still work. Repeat the rotation with three players if that mode is enabled.

## Implementation notes

- **Where it lives:** [`src/smw_player_setup.c`](../../../src/smw_player_setup.c) holds both screens and the alternating roster. `GameMode0A_PlayerSelect` asks it for the result before the stock menu, and the screens are drawn over the player-select scene after each frame, with the title's own Layer 3 font, the stock cursor (tile 0x2E in palette 7), and the players' standing sprites. An online session keeps the stock two-player select.
- **Results:** 1 Player and Local + Simultaneous return the stock one-player result (simultaneous play sets its own flags). Local + Alternating returns the stock two-player result and, for three or four players, turns on the roster. Online opens the frontend's Host/Join menu and stays on the screen.
- **Roster:** the stock game keeps two players in two slots. With three or four, the slots hold the player on turn and the one up next. At `OwProcess07_SwitchingPlayers` the player who just played is stored, and the next player with lives after the one coming up is loaded into the freed slot. Stored per player: lives, coins, power-up, Yoshi, reserve item, bonus stars, score, and overworld map, animation, position and destination. A player's first turn starts from the position of the player coming up, who has not moved yet, as the stock game starts a new player. When nobody else has lives, the freed slot keeps the player who just played (also out of lives), so the stock game lets the last player continue.
- **Continue:** a continue resets everyone's progress and starts again with Mario and Luigi in the slots, each at their stored position. With no level cleared, the stock game returns to the title instead, as before.
- **Identity:** the character on turn, not the slot, picks the player graphics (Toad's and Toadette's tiles are copied over GFX32 in RAM during their turns), the palette, the controls, the status-bar and course-clear name (the five-letter field shows TOAD and TOADE), and Luigi's start letters. The big START letters have no Toad or Toadette, so their turns show START alone. The overworld sprite, the border portrait and the stock "give lives" screen still use Mario and Luigi.
- **Character data:** `coop_characters.dat` version 2 stores each character's colors 6–15 for normal and fire, in the layout of the game's player palette, with colors 1–5 left to the fixed sprite palette. This lets the native player code draw Toad and Toadette.

## Verification

Run with scripted input on one machine:

- **Menus:** 1–4 player selection and roster, Back to file select, Back from setup with choices kept, disabled combinations and their reasons, Local + Simultaneous and the original two-player game launched from the menu, Online opening Host/Join for two players only, and a loopback host and join.
- **Four players:** a full rotation with handoffs at a course clear and at lost lives, power-ups, items and coins restored after a round, distinct overworld positions kept across three rounds, players running out of lives and being skipped down to one player continuing alone, a game over with Continue starting again with Mario, a shared unlock from Toad's clear, and a save reloaded with that unlock.
- **Three players:** a repeated Mario, Luigi, Toad rotation.
- **Not covered:** menu input from a physical controller (the menu reads the same SNES input as the keyboard), and a save prompt reached in play.
