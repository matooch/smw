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
| 3–4 | Online | Future work | Future work |

## Proposed four-player alternating rounds

Extend the original alternating game to **one active player at a time**. Use **Mario → Luigi → Toad → Toadette → Mario**. After a stock turn-ending event, hand off at the same overworld transition the original two-player game uses. Skip players who are out of lives. If only one remains, let them continue. A round ends when play has gone once through the remaining roster. Use a brief native-font notice such as **TOAD'S TURN** to make the handoff clear.

Preserve each player's lives, power-up, reserve item, coins, score, Yoshi, and overworld position as the original mode does for Mario and Luigi. Keep shared world progression and save behavior consistent with stock alternating play. Use the existing per-character look for Toad and Toadette in menus, gameplay, and turn indicators. The simultaneous HUD's shared lives, reserve, and rescue bubbles belong to simultaneous play.

Build the turn scheduler around a roster so the same logic can support three players by omitting Toadette. Start with local alternating. A future online version needs a separate design for more than two peers, including turn ownership, checkpoint compatibility, and reconnect.

## Implementation and checks

- [`src/smw_00.c`](../../../src/smw_00.c) contains `GameMode0A_PlayerSelect`, menu tile upload, and the original start sequence. [`src/main.c`](../../../src/main.c) initializes local simultaneous play and the online CLI paths.
- [`src/smw_04.c`](../../../src/smw_04.c) contains `OwProcess05_CheckPlayerSwitch` and `OwProcess07_SwitchingPlayers`. Audit two-player assumptions such as `player_current_character ^ 1` and two-slot state before adding the larger roster. Preserve the original two-player behavior.
- Verify 1–4 player selection, native glyphs and roster sprites, Back/Continue, menu input on keyboard and controller, disabled choices, two-player online Host/Join, and the existing simultaneous launch path. Use loopback for online checks.
- Test four-player local alternating through a complete rotation, with a stock life-loss handoff, a course clear, a player out of lives, and a single remaining player. Check distinct positions and inventories after returning to an earlier player. Confirm shared unlocks and existing saves still work. Repeat the rotation with three players if that mode is enabled.
