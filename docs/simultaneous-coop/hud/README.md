# Simultaneous co-op HUD handoff

Implement the [approved layout](approved-hud.png) on `feat/simultaneous-coop`. It applies to the simultaneous local co-op mode for two to four players.

## References

![Approved HUD mockup showing two- and four-player layouts](approved-hud.png)

- [Current gameplay](current-gameplay.png) shows the original HUD and the added per-player strip.
- [Current course clear](current-course-clear.png) shows the strip and the duplicate reserve icon during the tally.
- [Super Mario Bros. Wonder reference](wonder-reference.png) shows how a group of player heads can read clearly beside one shared life count.

The approved image uses the same gameplay scene for both examples. It establishes layout, spacing, selection, and hold feedback. The game supplies the final fonts and sprites.

## HUD

- Keep everything in one classic HUD band. Replace the name and life display at the upper left with the active player heads in player order and one shared lives count. Use the existing character sprites and each player's in-game palette.
- Remove the per-player strip and the large center item box. Put four smaller slots in the center. Keep empty frames visible and mark the selected occupied slot with a gold outline and chevron. Show the hold meter directly below that slot while Select is held.
- Use native status-bar tiles for lettering, digits, and counter symbols. Reuse the native reserve sprites with their palettes and animation. Draw the new slot frames, chevron, and meter on the game's pixel grid. Preserve the native bonus stars, timer, coins, and score and leave room for all four heads at classic width.
- Keep the HUD anchored as the camera zooms and players separate. Keep the course-clear tally legible.

## Shared lives

- Maintain one lives pool for the team. A 1-Up earned by any player adds to the pool. Each defeat that normally costs a life charges the pool once, including a defeat by player one.
- A surviving teammate can continue playing and rescue a bubbled player. Rescue carries no additional charge. Keep the existing distinction between taking a bubble voluntarily and taking a life-costing defeat.
- Define and test the zero-lives and full-team-defeat paths. Use existing course retry, checkpoint, and game-over flows where applicable. A surviving teammate should never trigger a premature level end merely because the defeated player was Mario.

## Shared reserve

- Store up to four items in a shared reserve with one selection. A short press of Select cycles to the next occupied slot and wraps. For example, with only slots 1 and 3 filled, selection goes 1 → 3 → 1. When empty, show only the frames and ignore Select.
- Hold Select to fill the meter. When it fills, drop one copy of the selected item above the player who held it. Releasing after the hold completes must not also cycle. After the drop, select the next occupied slot or clear the cursor when empty.
- Make the shared input deterministic when players press Select together. Resolve one gesture at a time, and consume the item only if the drop succeeds. Keep an existing stored item if the reserve is already full unless a replacement rule is agreed on.

## Code starting points

- [`src/smw_rtl.c`](../../../src/smw_rtl.c) contains `SmwDrawCoopStrip`, its temporary `kHudFont`, and `SmwHudItem`, which already reads native item tiles and palettes. `SmwDrawPpuFrame` captures the HUD separately from the world. Start there for the fixed HUD composition.
- [`src/smw_00.c`](../../../src/smw_00.c) contains the classic Layer 3 tilemap and `UpdateStatusBarCounters`, including the existing item-box draw path. Suppress the classic lives and reserve layers only in simultaneous co-op. Single-player and turn-based multiplayer keep their original HUD and behavior.
- The co-op runtime already handles defeats, rescues, 1-Ups, and player-specific item drops. Route those through the shared state and check both the native player and extra-player paths. Keep the shared state consistent through room transitions and verify any relevant save, load, or checkpoint path.

## Acceptance checks

- Launch `./smw --simultaneous-coop 2`, then repeat with 3 and 4. Check classic width, widescreen, camera zoom, and course clear. Verify the reserve sits in the original band and the old strip and big item box are gone.
- Exercise defeat and rescue for Mario and a teammate, a voluntary bubble, a full-team defeat, and a 1-Up. Confirm the shared display tracks each change once.
- Exercise empty, sparse, and full reserves, quick tap versus hold, release after a drop, two players pressing Select together, and a failed item spawn. Confirm the dropped item is associated with its requester and the HUD matches inventory afterward.
- Smoke-test the classic HUD and Select behavior outside simultaneous co-op.

## Implementation notes

- **Layout (classic width):** heads at x 6 with a 10 px step, then the lives as the classic count under the name (`x 5`, small digits); one 18 px slot per player, centred on x 116; the native timer, coins and score moved 6 px right, with the bonus stars on the row above the timer. The dragon coins move to the row above the heads. In widescreen with HUD edges on, the heads and lives anchor left, the slots stay centred and the counters anchor right.
- **Shared lives:** the pool is the native life count. A defeat while a teammate survives charges it once. A defeat at the last life marks the pool empty (shown as `x 0`) instead of going below zero, and the next 1-Up only refills it. A full-team defeat runs the native death sequence, which charges the life: a course retry while lives remain, the native game over at the last life or when empty.
- **Shared reserve:** it holds one item per player. A power-up the game would store goes to the first empty slot; with every slot full, the stored items stay. A hold of 24 frames drops the item from the top of the screen above the holder. The drop uses a free sprite slot only (the native drop overwrites one), so with none free the item stays in its slot. When players press Select together, the lowest player number takes the gesture; the others must press again once it ends. Bubbled players cannot start a gesture.
- **Persistence:** lives and the reserve carry through rooms, retries and levels, and reset when a new game starts. Neither is written to the save file, as in the original game.
- **Level transitions:** the co-op HUD is used from the level's fade-in to its fade-out, so the classic status bar never shows first.
