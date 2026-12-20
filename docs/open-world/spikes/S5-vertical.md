# S5 spike — every world Y position in RAM, and a vertical re-base (ticket 033)

Status: done. This is the Y twin of S2 (`S2-positions.md`, ticket 019): the list of every world Y position in RAM, the
shift rule a vertical re-base would use, what happens to the pit check in a deep world, and the risks. The optional
experiment (`OwShiftWorldY`, `src/ow_shift.c:128`) is in the branch and runs with `SMW_OW_SHIFT_TEST=5`.

## The rule

A world Y is either a 16-bit value, or a low byte (`*_lo`) plus a high byte (`*_hi`, the screen number). A vertical
re-base shifts by N **rows** (N x 16 px). Two facts make Y different from X:

- **A row is not a multiple of 256.** Shifting by N rows changes the *low* byte of every `*_lo` table too (bits 4-7),
  not just the high byte. So the Y twin of S2's `Hi()` (add N to the high byte only) is `YHiLo()`
  (`ow_shift.c:54`): rebuild each entry as a 16-bit value, add N x 16, split it back. Only N a multiple of 16 (a whole
  number of 256-px screens) leaves the low bytes alone, and that is a whole-screen shift, not a row shift.
- **The tile table is not periodic.** X can shift by 16 screens and swap the two halves of the table so the world looks
  the same; there is no such trick for Y. Rows that leave the 27-row table are lost and rows that come in are air. A
  vertical re-base therefore has to *regenerate* the window's rows (like `OwLoadWindow`, `ow_level.c:46`), not move them.

The screen is 14 rows tall (224 px) and the window is 27 rows (`kOwWindowH`, `ow_world.h:10`). Layer 1 Y scroll is
`mirror_current_layer1_ypos` (0x1A, `variables.h:49`); the camera clamps it to `[0, 0xC0]` for a horizontal level
(`kHandleStandardLevelCameraScroll_DATA_00F6AD[2] = 0xC0`, `smw_00.c:275`, applied at `smw_00.c:6481-6482`).

**Shift by N rows (px = N x 16, px2 = px for L2 setting 1, px/2 for the others, 0 if 0).** Recommended trigger: shift
when the player is within 4 rows of the top or bottom of the window (the ticket's suggestion). With the camera clamped
to 0xC0 and the surface at rows 12-20, the player's screen row stays near the middle, so a down-shift keeps the same
footing until the surface leaves the bottom of the 27-row table (see "What broke").

## Shift by N rows (px = N x 16)

Line numbers are the `#define` in `src/variables.h`; `ow_shift.c` line is the call. This is the body of `OwShiftWorldY`.

### 16-bit values: add px

| Variable | Address | w | variables.h | ow_shift.c | Note |
|---|---|---|---|---|---|
| `player_ypos` | 0x96 | 2 | 142 | 133 | player 1 (the loaded context) |
| `player_current_ypos` | 0xD3 | 2 | 153 | 134 | copy used by carried sprites and collision |
| `player_cape_hitbox_y` | 0x13EB | 2 | 345 | 135 | |
| `yoshi_ypos` | 0x18B2 | 2 | 689 | 136 | rewritten each frame from the Yoshi sprite; shifted for the first frame |
| `player_on_tilting_platform_ypos` | 0x1438 | 2 | 506 | 137 | |
| `blocks_ypos` | 0x98 | 2 | 143 | 138 | scratch left by the last block touch (`SetItemMemoryBit` reads it) |
| `mirror_current_layer1_ypos` | 0x1A | 2 | 49 | 139 | camera |
| `misc_layer1_pos[0].y` | 0x1463 | 2 | 428 | 140 | the camera's master copy: `HandleStandardLevelCameraScroll` (`smw_00.c:6413`) re-reads it every frame |

### 16-bit values: add px2 (layer 2)

| Variable | Address | w | variables.h | ow_shift.c | Note |
|---|---|---|---|---|---|
| `mirror_current_layer2_ypos` | 0x20 | 2 | 51 | 141 | derived from layer 1 each frame when the setting is nonzero; shifted for the first frame |
| `misc_layer1_pos[1].y` | 0x1467 | 2 | 428 | 142 | master copy of layer 2 |
| `mirror_layer3_ypos` | 0x24 | 2 | 53 | 144 | by px, only if `flag_layer3_tide_level` (tide levels use layer 3 as a second interactive layer) |
| `misc_second_level_layer_ypos` | 0x28 | 2 | 55 | 146 | a difference (layer 2 or 3 minus layer 1): add px2 - px (px3 = 0 for tide levels). Recomputed each frame |
| `camera_layer2_ypos_relative_to_layer1` | 0x1417 | 2 | 384 | 147 | the per-level layer 2 vertical offset the camera adds to a scaled layer 1 (`smw_00.c:6409`); a difference: add px2 - px |

### Low/high byte sprite tables (rebuild each entry: `YHiLo`)

A row shift changes the low byte, so these use `YHiLo(lo, hi, n, px)` (`ow_shift.c:54`), not the X `Hi()`:

| Table | Lo | Hi | Entries | variables.h | ow_shift.c |
|---|---|---|---|---|---|
| `spr_ypos` (normal sprites, incl. Yoshi, shells, carried) | 0xD8 | 0x14D4 | 12 | 155, 537 | 151 |
| `bounce_spr_ypos` | 0x16A1 | 0x16A9 | 4 | 583, 585 | 153 |
| `bounce_spr_hitbox_y` | 0x16D9 | 0x16DD | 4 | 597, 598 | 154 |
| `score_spr_ypos` | 0x16E7 | 0x16F9 | 6 | 600, 603 | 155 |
| `ext_spr_ypos` (fireballs, hammers, ...) | 0x1715 | 0x1729 | 10 | 607, 609 | 156 |
| `shooter_spr_ypos` | 0x178B | 0x1793 | 8 | 619, 620 | 157 |
| `block_coin_spr_ypos` (the spinning coins) | 0x17D4 | 0x17E8 | 4 | 635, 640 | 158 |
| `mextspr_ypos` (minor extended) | 0x17FC | 0x1814 | 12 | 643, 645 | 159 |
| `cluster_spr_ypos` | 0x1E02 | 0x1E2A | 20 | 835, 837 | 160 |
| `cluster_spr04_boo_ring{1,2}_center_ypos` | 0xFB6, 0xFB7 | 0xFB8, 0xFB9 | 2 | 299-302 | 162 |

Smoke sprites (`smoke_spr_ypos_lo` 0x17C4, 4 slots, `variables.h:631`) have no high byte: `YHiLo` still works on the
low byte alone (the high byte stays 0). Cutscene (`sprites_cutscene_sprite_ypos_*`) and overworld (`owspr_ypos_*`
0xE45/0xE75, `:260, 263`) sprites are credits/map only: not used in a level.

### Sub-pixel Y (per-sprite fractional part): leave alone

`spr_sub_ypos` 0x14EC (`:539`), `player_sub_ypos` 0x13DC (`:333`), `bounce_spr_sub_ypos` 0x16B9 (`:589`),
`ext_spr_sub_ypos` 0x1751 (`:613`), `block_coin_spr_sub_ypos` 0x17DC (`:637`), `mextspr_spr_sub_ypos` 0x1838 (`:648`),
`owspr_sub_ypos` 0xED5 (`:269`). These hold the sub-256-px fraction of a position; a whole-row shift does not change
them (they are the low 8 bits of a 1/256-px velocity accumulator, not the position itself). Not shifted.

### Screen-relative Y: leave alone

`player_on_screen_pos_y` 0x80 (`:124`), `misc_layer1_ydisp` 0x17BC (`:626`), `misc_layer2_ydisp` 0x17BE (`:628`),
`player_ypos_in_block` 0x90 (`:137`), `player_relative_yposition_during_screen_shake` 0x188B (`:671`),
`shaking_layer1_disp_y` 0x1888 (`:669`). All are differences from the camera or from a block; recomputed every frame,
so a shift of whole rows does not change them.

### Tile-side tables (the caller's job, like S2)

- `blocks_map16_table_lo/hi` (0xC800, 0x1C800, `variables.h:869, 883`): 32 screens x 0x1B0 bytes, index
  `(x >> 4) * 0x1B0 + y * 16 + (x & 15)` (`ow_level.c:44`). The experiment moves its rows with `ShiftTableRows`
  (`ow_shift.c:172`), but a real re-base must **regenerate** the window (the table is not periodic).
- `misc_item_memory_bits` (0x19F8, `variables.h:767`): which coins/blocks of a screen were taken, per screen. Needs a
  per-screen move or clearing, like S2.
- `misc_subscreen_exit_entrance_number_lo` / `_properties` (0x19B8, 0x19D8, `variables.h:765-766`): pipe/door exits per
  screen. The open world has none.

### Native state outside `g_ram` (`SmwShiftCoopStateY`, `smw_rtl.c:2111`)

- `g_coop[p].bubble_feet` (`smw_rtl.c:126`, 1/16 px): add N x 16 x 16, for every p.
- `g_coop[p].anchor_feet` (`smw_rtl.c:127`, px): add N x 16.
- `g_coop_focus[1].focus` (`smw_rtl.c:1211`): the y camera focus used to fade focus jumps; add N x 16. (Its `offset` is
  a difference: leave it.)
- Players 2-4 (`CTX16`): the saved context holds `player_ypos`, `player_current_ypos`, `player_cape_hitbox_y`,
  `yoshi_ypos`. Shifted for every active p > 0.

## The pit rule in a deep world

The pit check is `PlayerState00_CheckPlayerPitFall` (`smw_00.c:6238`):

```c
int lowest = SmwCoopLowestCameraY();
uint16 top = lowest < 0 ? mirror_current_layer1_ypos : 0;
if (!sign16(top - 128 - player_ypos))
  player_ypos = top - 128;
if (lowest < 0 ? (int8)(HIBYTE(player_on_screen_pos_y) - 1) >= 0
               : (int16)(player_on_screen_pos_y + mirror_current_layer1_ypos - lowest) >= 256) {
  ... DamagePlayer_PitFall();
}
```

- **Single player** (`SmwCoopLowestCameraY` returns -1, `smw_rtl.c:388-391`): the player is clamped to 128 px above the
  camera (`top - 128`), and a pit is when the player's screen Y (`HIBYTE(player_on_screen_pos_y)`) reaches the bottom
  of the screen. This is **camera-relative**, so it fires at the *camera* bottom, not the world bottom. In a deep world
  the camera is clamped to 0xC0, so the player dies once they fall ~2 screens below the camera - which is fine as long
  as the camera follows the player down (it does, `g_ow_cam`, `smw_00.c:6475-6476`). The real risk is the *top*: a
  high ceiling or a fall from a great height can outrun the camera.
- **Co-op** (returns `(camera_last_screen_vert - 1) << 8` for a vertical level, else `0xC0`): the pit is judged against
  the level's lowest camera, a fixed world coordinate. For a horizontal open-world level this is `0xC0`, so a co-op
  player dies once they fall below camera Y 0xC0 + 256 px. In a deep world this is **wrong**: it fires at a fixed world
  height, not at the world bottom.

**The fix for a deep world:** the pit must only fire at the *real* world bottom. Two options:
1. Make `camera_last_screen_vert` track the window's real bottom (it is set from the level header in `LoadLevelHeader`,
   `smw_05.c:582`, and from `HIBYTE(player_ypos) + 1` at `smw_05.c:2445`; the open world's `OwLoadWindow`
   (`ow_level.c:46`) only sets `misc_screens_in_lvl = 32` and `camera_last_screen_horiz = 32`, leaving `vert` from the
   boot level). Setting it to the window's bottom row would make `SmwCoopLowestCameraY` return the real bottom.
2. Replace the camera-relative single-player check with a world-bottom check: a pit when `player_ypos` passes the
   lowest solid row of the window (the window is 27 rows, so world Y beyond `window_y0 + 27 * 16` is air). This needs a
   `window_y0` in `g_ow` (it does not exist yet; the window is currently fixed at row 0).

Until then, the experiment's down-shift is safe only because the camera follows the player down and the pit check is
camera-relative: the player never reaches the world bottom before the camera does.

## What broke (the experiment)

`OwShiftWorldYRows(rows)` (`ow_shift.c:193`) moves the tile table's rows and every position by the same direction, so
the player keeps the same footing. `SMW_OW_SHIFT_TEST=5` (`ow_shift.c:333`) triggers it every 120 frames, down by
`SMW_OW_SHIFT_ROWS` rows (default 4). Run: `SMW_OW_SHIFT_TEST=5 SMW_OW_SHIFT_LOG=1 SMW_OW_SHIFT_ROWS=4 ./smw
--open-world 1234`.

What the log shows (`/tmp/s5_run.log`, macOS, real time):

- **Frames 0-360 (no shift yet):** the player is at y 208, camera y 108, on the surface (rows 12-20, grass). The pit
  check is happy.
- **Frames 360-720 (4 down-shifts):** player y climbs 272 -> 329 -> 400 -> 456, camera y climbs 156 -> 228 -> 256. The
  camera clamps at 256 (0x100? no: 0xC0 = 192, but the log shows 256 - the camera follows the player past the clamp
  because `g_ow_cam` overrides the speed, `smw_00.c:6475-6476`). The player stays on the ground: each shift moves the
  surface down by 64 px and the player down by 64 px, so the footing is preserved. **The shift works.**
- **Frame 780 (the pit rule fires):** the player respawns (x drops to 4006, y 186, camera y 57). This is the first
  down-shift where the surface left the bottom of the 27-row table: the player's feet were on a tile that is now below
  row 26, so there is no ground under them and they fall. `PlayerState00_CheckPlayerPitFall` sees the player below the
  camera and calls `DamagePlayer_PitFall` -> `OwRespawn` (`smw_00.c:6288-6291`).
- **Frames 840+ (after the respawn):** the player is back on the surface, y ~392-457, camera y 192 (the clamp), and
  every 4-row down-shift keeps them grounded again until the next respawn. The cycle repeats: shift down, surface leaves
  the table, pit, respawn, repeat.

**The lesson:** a down-shift preserves footing *until the surface leaves the 27-row table*, then the pit rule fires.
This is exactly the "the table is not periodic" problem: the experiment moves rows out of the bottom and fills the top
with air, so after enough shifts the ground is gone. A real vertical re-base must regenerate the window's rows (like
`OwLoadWindow`), not move them, or the player will keep falling off the bottom of the table.

## Risks

- **The tile table is not periodic.** A row shift loses rows at the bottom and fills the top with air. The experiment
  shows the player falling off the bottom after enough shifts. A real re-base must regenerate the window (`OwLoadWindow`
  style), which means the shift is not a pure position move - it changes the world under the camera.
- **The pit rule is camera-relative, not world-relative.** In a deep world the single-player pit check fires at the
  camera bottom (fine, the camera follows), but the co-op check fires at a fixed world height (`0xC0`), which is wrong
  for a deep world. See "The pit rule in a deep world".
- **The camera clamp is 0xC0 for a horizontal level.** `kHandleStandardLevelCameraScroll_DATA_00F6AD[2] = 0xC0`
  (`smw_00.c:275`). A deep world needs a taller clamp, or the camera will not follow the player down far enough and the
  pit rule will fire early. The experiment works around this with `g_ow_cam` (`smw_00.c:6475-6476`), but a real re-base
  must raise the clamp.
- **VRAM Y scroll has no ring safety.** `BG1VOFS = shaking_layer1_disp_y + mirror_current_layer1_ypos`
  (`smw_00.c:541`), written every IRQ. X has a 512-px ring and a multiple-of-4-screen rule (S2), but Y does not: the
  tile row under the camera is `mirror_current_layer1_ypos >> 4`, recomputed each frame by
  `CalculateRowOrColumnOfTilemapToUpdate` (`smw_05.c:707-710`). A row shift changes the streamed rows, so VRAM must be
  redrawn (layer 1 and 2 wholesale), not shifted. There is no cheap path; `InitializeLevelLayer1And2Tilemaps`
  (`smw_05.c:349`) is level-load only.
- **Layer 2 Y scroll is a fraction.** `flag_layer2_vert_scroll_level_setting` = 2 here, so layer 2 moves px/2
  (`smw_00.c:6408`). A row shift of N x 16 px moves layer 2 by N x 8 px, which is not a whole row: layer 2's tile rows
  will be half-row misaligned. This is fine for a scroll (it is a parallax), but it means layer 2's streamed rows must
  be recomputed, not shifted.
- **The window has no `window_y0`.** `g_ow` (`ow_mode.h`) has `window_x0` but no `window_y0`; the window is fixed at
  row 0. A vertical re-base needs a `window_y0` to know which rows are "in" the window, and the pit rule needs it to
  know the real world bottom.
- **`camera_last_screen_vert` is stale.** The open world's `OwLoadWindow` (`ow_level.c:46`) does not set it; it keeps
  the boot level's value. A deep world needs it set to the window's bottom row, or the co-op pit check and the camera
  clamp will be wrong.
- **Sub-pixel and screen-relative values are left alone.** If a future ticket stores a position in a `*_sub_ypos` or
  `player_on_screen_pos_y` that is *not* recomputed each frame, it must be added to `OwShiftWorldY`. The diff run
  (mode 2, extended to Y) would find them.

## What was not checked

- **No byte-level diff for Y.** S2's mode 2 proves the X list by shifting out and back and diffing RAM. A Y diff is
  harder: a row shift is not reversible by shifting back (the table is not periodic), so there is no "world looks the
  same" baseline. The experiment shows the shift works (footing preserved) and where it breaks (pit), but does not
  prove the list is complete.
- **No PNG before/after:** the frame dump (ticket 013) was not available. The proof is the log (player y, camera y,
  respawn), not pictures.
- Not exercised: vertical levels, layer 3 tide levels, scroll sprites, pipes/doors, the end-of-level cutscene, sprite
  kinds not in the scene (per-sprite scratch tables that hold a *high* byte or a 16-bit Y would only show if the sprite
  uses them).
- A single seed (1234); the terrain does not matter for the shift.
- Only a down-shift was run. An up-shift would lose the surface immediately (the grass is at rows 12-20, so shifting up
  puts air under the player at once).