# S2 spike — every world X position in RAM (ticket 019)

Status: done. The list below is the body of `OwShiftWorld` (`src/ow_shift.c:56`), which 021 can call as is. It moves
the whole simulation by N screens; the tile table is the caller's job (the spike's test swaps its two halves).

## The rule

A world X is either a 16-bit value, or a low byte (`*_lo`) plus a high byte (`*_hi`, the screen number). Shifting by
N screens (N x 256 px) leaves **every low byte alone**: only 16-bit values (add N x 256) and high bytes (add N) change.
So a variable that holds only a low byte needs nothing, and the many per-sprite scratch tables that store "my X low
byte" (Wiggler segment history `spr86_wiggler_segment_pos_table`, smoke sprites, boo-ring centre lows, ...) are safe.
Y is untouched (the shift is horizontal). A vertical re-base would use the same list with the Y twin of each name.

**N must be a multiple of 4 (1024 px), and the tile ring must be left alone.** Layer 1's VRAM tilemap is a 512 px
ring and layer 2 scrolls at half speed (`flag_layer2_horiz_scroll_level_setting` = 2 here, so L2 moves N x 128 px):
with N a multiple of 4 both scroll registers keep their low 9 bits, so VRAM needs no redraw when the tiles in the new
window are the same as before. With any other N, or if the tile content under the camera changes, redraw layer 1
(see "Reset, don't shift").

## Shift by N screens (px = N x 256, px2 = px for L2 setting 1, px/2 for the others, 0 if 0)

Line numbers are the `#define` in `src/variables.h`; "w" = width in bytes. `ow_shift.c` line is the call.

### 16-bit values: add px

| Variable | Address | w | variables.h | Note |
|---|---|---|---|---|
| `player_xpos` | 0x94 | 2 | 141 | player 1 (the loaded context) |
| `player_current_xpos` | 0xD1 | 2 | 152 | copy used by carried sprites and collision |
| `player_cape_hitbox_x` | 0x13E9 | 2 | 344 | |
| `yoshi_xpos` | 0x18B0 | 2 | 688 | rewritten each frame from the Yoshi sprite; shifted for the first frame |
| `player_on_tilting_platform_xpos` | 0x1436 | 2 | 505 | |
| `blocks_xpos` | 0x9A | 2 | 144 | scratch left by the last block touch (`SetItemMemoryBit` reads it) |
| `mirror_current_layer1_xpos` | 0x1A | 2 | 48 | camera |
| `misc_layer1_pos[0].x` | 0x1462 | 2 | 428 | the camera's master copy: `HandleStandardLevelCameraScroll` (`smw_00.c:6320`) re-reads it every frame |
| `camera_xy_layer1_vramupd_left_up` / `_right_down` | 0x4D / 0x4F | 2 | 81, 82 | the column last uploaded (`x & 0xFFF0`); `0xFFFF` = none, leave that |

### 16-bit values: add px2 (layer 2)

| Variable | Address | w | variables.h | Note |
|---|---|---|---|---|
| `mirror_current_layer2_xpos` | 0x1E | 2 | 50 | derived from layer 1 each frame when the setting is nonzero; shifted for the first frame |
| `misc_layer1_pos[1].x` | 0x1466 | 2 | 428 | master copy of layer 2 |
| `camera_xy_layer2_vramupd_left_up` / `_right_down` | 0x51 / 0x53 | 2 | 83, 84 | as layer 1; `0xFFFF` = none |
| `mirror_layer3_xpos` | 0x22 | 2 | 52 | by px, only if `flag_layer3_tide_level` (tide levels use layer 3 as a second interactive layer) |
| `misc_second_level_layer_xpos` | 0x26 | 2 | 54 | a difference (layer 2 or 3 minus layer 1): add px2 - px (px3 = 0 for tide levels). Recomputed each frame, found by the diff run |

### Tile column indices (add px / 16 = N x 16, layer 2: px2 / 16)

`camera_layer1_row_column_to_update_left_up/_right_down` 0x45 / 0x47 (`variables.h:77-78`) and the layer 2 pair 0x49 /
0x4B (`:79-80`). Recomputed from the camera each frame by `CalculateRowOrColumnOfTilemapToUpdate` (`smw_05.c:707`);
shifted so the frame after a shift sees no change.

### High-byte tables (add N to each of the entries)

| Table | Address | Entries | variables.h | Low byte table |
|---|---|---|---|---|
| `spr_xpos_hi` (normal sprites, incl. Yoshi, shells, carried sprites) | 0x14E0 | 12 | 538 | `spr_xpos_lo` 0xE4 (156) |
| `bounce_spr_xpos_hi` | 0x16AD | 4 | 586 | 0x16A5 (584) |
| `bounce_spr_hitbox_x_hi` | 0x16D5 | 4 | 596 | 0x16D1 (595) |
| `score_spr_xpos_hi` | 0x16F3 | 6 | 602 | 0x16ED (601) |
| `ext_spr_xpos_hi` (fireballs, hammers, ...) | 0x1733 | 10 | 610 | 0x171F (608) |
| `shooter_spr_xpos_hi` | 0x17A3 | 8 | 622 | 0x179B (621) |
| `block_coin_spr_xpos_hi` (the spinning coins) | 0x17EC | 4 | 641 | 0x17E0 (638) |
| `mextspr_xpos_hi` (minor extended) | 0x18EA | 12 | 727 | 0x1808 (644) |
| `cluster_spr_xpos_hi` | 0x1E3E | 20 | 838 | 0x1E16 (836) |
| `cluster_spr04_boo_ring{1,2}_center_xpos_hi` | 0xFB4, 0xFB5 | 2 | 297, 298 | 0xFB2, 0xFB3 |

Smoke sprites (`smoke_spr_xpos_lo` 0x17C8, 4 slots, `variables.h:632`) have no high byte at all: nothing to do.
Cutscene sprites (`sprites_cutscene_sprite_xpos_hi` 0xB6E, `:194`) and the overworld sprites are credits/map only:
not used in a level.

### Per-screen tables (indexed by screen number): rotate/move with the tiles

These are tile-side data, so the re-base that moves the tiles must move them too (the spike swaps halves for +-16):

- `blocks_map16_table_lo/hi` (0xC800, 0x1C800, `variables.h:869, 883`): 32 screens x 0x1B0 bytes, index
  `(x >> 4) * 0x1B0 + y * 16 + (x & 15)` (`ow_level.c:32`). Not a position, but the other half of the world.
- `misc_item_memory_bits` (0x19F8, three sets of 0x80 bytes, 4 bytes per screen: `SetItemMemoryBit`,
  `smw_00.c:3226`): which coins/blocks of a screen were taken. Needs the same per-screen move (or clearing for
  re-streamed screens, since open-world edits are tracked elsewhere).
- `misc_subscreen_exit_entrance_number_lo` / `_properties` (0x19B8, 0x19D8, 32 entries each): pipe/door exits per
  screen. The open world has none.

### Native state outside `g_ram` (`SmwShiftCoopState`, `smw_rtl.c:2088`)

- `g_coop[p].bubble_x` (`smw_rtl.c:126`, 1/16 px): add N x 256 x 16, for every p.
- `g_coop_focus[0].focus` (`smw_rtl.c:1207`): the x camera focus used to fade focus jumps; add px. (Its `offset` is
  a difference: leave it.)
- Players 2-4 (`kCtxRanges`, `smw_players.c:32`): the saved context holds `player_xpos`, `player_current_xpos`,
  `player_cape_hitbox_x`, `yoshi_xpos`. Shifted through `SmwPlayerCtxByte(p, ...)` (`CTX16`) for every active p > 0.
  The copy of player 0 in `g_ctx_ram[0]` is dead storage while player 0 is loaded (it is rewritten by
  `SmwPlayerCtxStore` before any read), so it is left stale; it shows up in a rollback-state byte diff (see below) and
  nowhere in the gameplay hash.
- `g_ow` (`ow_mode.h`) holds no positions. Later tickets that add positions there (hotbar aim, creeps) must be added
  to `OwShiftWorld`.

## Reset, don't shift

- **Sprite load status** (`sprites_load_status`, 0x1938, `variables.h:764`; `spr_load_status_table_index` 0x161A):
  in open-world mode `ParseLevelSpriteList` and `LoadSpritesOnLevelLoad` return at once (`smw_02.c:3061`, `:3395`), so no
  level sprite ever spawns and the table stays zero. Nothing to shift. A future creature spawner must keep its own list
  keyed by world position, not by level sprite index.
- **VRAM upload queue**: `blocks_layer1_vramupload_address` 0x1BE4 / tiles buffer 0x1BE6 and the layer 2 pair 0x1CE6 /
  0x1CE8 (`variables.h:810-813`), plus `stripe_image_upload_data`. They hold VRAM addresses (ring-relative, so valid after a
  shift of a multiple of 4 screens) and tile numbers for the old tiles. If the re-base changes tile content under the
  camera, drop any pending upload and redraw layer 1 and 2 wholesale: `InitializeLevelLayer1And2Tilemaps`
  (`smw_05.c:349`) is the existing 32-column redraw; it is level-load only (forced blank), so 021 needs a cheaper path
  or a one-frame blank. Also set `camera_xy_layer{1,2}_vramupd_*` to `0xFFFF` afterwards, as that routine does.
- `camera_layer{1,2}_scrolling_direction` (0x55, 0x56): a direction, not a position; keep.
- `camera_pos_for_scroll` (0x142C), `player_on_screen_pos_x` (0x7E), `misc_layer1_xdisp` (0x17BD): screen-relative; a
  shift of whole screens does not change them.
- The rollback ring in `coop.c` (32 snapshots): a re-base is a function of simulation state, applied on the same frame
  on every machine, so rollback across it re-applies it. Do not trigger it from anything local (camera of one
  window, input timing).
- PPU wide-view caches (`ppu->wideLeft/Right`, `g_local_coop_extra_rows`) are rebuilt each frame.
- Lunar Magic state (`L1_Screen_Lo/Hi`, `lm_*`, `lm.c`): only for LM ROMs; not used (the stock layout is). Not checked.

## What proves the list

Everything is in `src/ow_shift.c` and runs only with `SMW_OW_SHIFT_TEST`:

| Mode | What it does |
|---|---|
| 1 | scene + every 120 frames (from 360) shift +16 / -16 screens (+-4096 px) and swap the tile table halves |
| 2 | scene; every 100 frames: save state, run 60 frames plain, reload, shift out, run the same 60 frames, shift back; compare the whole `g_ram`, VRAM and the whole rollback state |
| 3 | scene only (baseline) |
| 4 | like 2 with a shift of zero (control: what the replay alone changes) |

The scene (`SMW_OW_SHIFT_SCENE`): unset = a scripted pad (right 5 s, left 5 s, Y held, B every 50 frames), a carried
green shell (status 11) and a Yoshi 100 px ahead; 1 = Mario drops onto a Yoshi and rides it (`player_riding_yoshi_flag`
= 1); 2 = a "zoo" of 11 sprite kinds (Goomba, Bob-omb, Lakitu, Boo, Wiggler, Chargin' Chuck, Thwomp, Bullet Bill, Yoshi
egg, P-switch, Koopa) with Mario invincible. `SMW_OW_SHIFT_OMIT=<mask>` leaves a group out (negative control).

Results (`./smw --open-world 1234`, macOS, real time):

- **Mode 1 + `SMW_OW_SELFCHECK=1`, 4,680 frames, 37 shifts, each of the three scenes**: 13 self-checks `ok`, none
  `MISMATCH`. The gameplay hash at every frame in an unshifted phase equals the hash of the mode-3 baseline run
  (21 of 21 compared), so a shift out and back changes nothing in the simulation. In the shifted phase the log shows the
  player at x 4726 and the shell and Yoshi at 4735 / 4452 (the same positions +4096).
- **Mode 2, 16-18 windows per scene (frames 429-2829+), single player, all three scenes**: `g_ram` 0 bytes differ, VRAM same, every
  window. The first run (before `misc_second_level_layer_xpos` was added) found 1 byte at 0x27; that is how the layer
  difference was found.
- **Mode 2 with `--simultaneous-coop 2` and `4`**: `g_ram` 0 bytes differ. The rollback-state diff shows 5 bytes:
  the 4 high bytes of player 0's dead context copy (see above) and 1 byte of the PPU's mode-7 H-scroll shadow
  (`m7matrix[6]`, the last BG1HOFS write, 13 bits: it holds bit 12 of x). Mode 4 (zero shift) shows 0, so they come from
  the shift, and are not state the game reads.
- **Negative controls** (the diff run does see a missed variable): leaving out `spr_xpos_hi` -> 204 bytes differ in
  the first window and 2-10 in most others; leaving out the layer 2 camera -> 2 bytes every window; leaving out the
  layer 1 streaming registers -> 1 byte in alternate windows; leaving out `SmwShiftCoopState` (2P) -> the state diff
  rises from 5 to 11-12 bytes and `g_ram` differs in the camera (36 bytes in the first window). Leaving out `yoshi_xpos`
  shows nothing, because the game rewrites it every frame before it is read.

## What was not checked

- **No PNG before/after**: the frame dump (ticket 013) was not available. The proof is the byte-level diff of RAM, VRAM
  and the rollback state, not pictures. The tile swap stands in for "moving tiles": it makes the world look the same,
  so any position left behind would teleport.
- Mode 2's native-state coverage is `g_coop[].bubble_x` and `g_coop_focus` only through the state diff; no scene made a
  player float in a bubble or die, so those two fields are shifted by reading the code, not seen to matter.
- Not exercised: Lunar Magic paths, vertical levels, layer 3 tide levels, scroll sprites (`l1_l2_scroll_spr_*`),
  pipes/doors, the end-of-level cutscene, the credits, sprite kinds not in the three scenes (per-sprite scratch tables
  that hold a *high* byte or a 16-bit X would only show if the sprite uses them in a 60-frame window).
- N other than +-16 screens was not run (the half-swap needs exactly half the table); the multiple-of-4 rule is from
  reading the scroll code and the 512 px ring, and from the fact that 4096 passes.
- A single seed (1234); the terrain does not matter for the diff.
