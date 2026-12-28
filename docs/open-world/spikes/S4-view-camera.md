# S4 spike: a camera per player online (ticket 023)

Status: done. Branch `ow/023-spike-view-camera`. All `file:line` cites are `src/` at the head of this branch (the
experiment commit adds 42 lines to `smw_rtl.c` from line 1929, so cites there are to the code below it).

## Answer in one paragraph

Yes, with caveats. Keep one shared, deterministic simulation camera in `g_ram` and give every client a local,
render-only **view camera** that never touches `g_ram`, the hash or a snapshot. The port already has three of the
four pieces: layer 1 can be drawn straight from the level table instead of VRAM (used by co-op zoom), the PPU can
be run again on a scratch copy, and sprite positions can carry a wide `int16` x. The experiment below shows layer 1
at a +128 px view offset coming out right. The missing piece is not the picture, it is **what exists to draw**:
sprites, players and their OAM entries are only produced for about 160 px around the simulation camera, so a view
centred on a player far from that camera has terrain but no sprites. Fixing that means widening the sprite
alive/cull region to the union of the players' views (a simulation change, but not a second camera). Recommended:
**Option A+ (render-only view pass, plus a union activity region)**, built in the ticket order at the end.

## 1. What in the simulation depends on the camera

The camera is `mirror_current_layer1_xpos/ypos` (`0x1A`...) and layer 2 `mirror_current_layer2_*`. There are about
510 references in 9 files (`grep -c` per file: `smw_00` 86, `smw_01` 59, `smw_02` 196, `smw_03` 24, `smw_04` 48,
`smw_05` 44, `smw_0c` 44, `smw_rtl` 11; `smw_04`/`smw_0c` are mostly overworld/title code). The ones that matter
for a level:

| Dependence | Where | Effect of a different camera |
|---|---|---|
| Camera follow | `HandleStandardLevelCameraScroll` `smw_00.c:6320-6395`; co-op focus `SmwLocalCoopCameraFocus` `smw_rtl.c:1221` (called at `smw_00.c:6335,6352,6358,6408`) | Already deterministic and in `g_ram`. Co-op focus = max(mean, leader - 96) (`smw_rtl.c:1238`, `kCoopLeaderLead` `smw_rtl.c:107`). |
| Layer 2 scroll | `smw_00.c:6376-6385`: L2 x = L1 x or L1 x >> 1 (and y) | Pure function of the layer 1 camera, so the view pass can recompute it for its own camera. |
| Player edge clamp | `HandlePlayerLevelColl_00E98C` `smw_00.c:5222-5240` blocks the player at the camera edge; co-op overrides with level edges via `SmwCoopLevelEdges` `smw_rtl.c:375`, and falls via `SmwCoopLowestCameraY` `smw_rtl.c:384` | Only active inside `SmwLocalCoopRoom()` (`smw_rtl.c:189`). The open world must count as a co-op room or players cannot separate. |
| Level sprite spawn from the list | `ParseLevelSpriteList` `smw_02.c:3061`, `..._LoadSpriteLoopStrt` `smw_02.c:3213`, wide loader `LoadWideLevelSprites` `smw_02.c:3031`, range `SmwLevelSpriteInWideRange` `smw_rtl.c:81` with margin 160 (`smw_rtl.h:135`) | **Skipped in open-world mode**: `if (g_ow.active) return;` `smw_02.c:3062`. The open world spawns its own sprites (PLAN phase 4), so this one goes away. |
| Despawn off-screen | `SubOffscreen_Bank01_01AC33` `smw_01.c:3694-3724` (x test skipped when `SmwSpriteInWideRange`, y erase `smw_01.c:3708-3711`); copies in `smw_02.c:5486-5530` (bank 02) and `smw_03.c:277...` (bank 03); `spr_xoffscreen_flag` `smw_01.c:3052` | Real simulation dependence, replicated per bank. Must test against the union of player view windows. |
| Draw cull (no OAM at all) | `GetDrawInfo_Bank01_ReturnsTwice` `smw_01.c:3050-3069` returns `idx = 0xff` when `x+0x40-cam >= 0x180` unless `SmwSpriteInWideRange`; vertical tiles hidden by `spr_yoffscreen_flag` `smw_01.c:3064-3066`, `3072-3084` | It decides whether OAM exists at all. Sprites outside about -160..416 px of the sim camera never get tiles. |
| OAM x is a byte | sprite code writes `r0 = xpos_lo - cam_lo` (`smw_01.c:3058`, `4580`); 128 OAM entries, fixed OAM slot per sprite slot (`kProcessNormalSpritesSpriteOAMIndexes` `smw_01.c:804`) | An 8 bit x plus a size-bit high bit means +-256 px at most. The port widens this with `wideSpriteX[128]` (int16, `ppu.h:144`), written at `smw_01.c:2655,2757,4590,5763` as `sprite x - sim camera`, but **only for some draw routines** (four sites). Y has no wide twin. |
| Extra players | tiles captured from OAM during `PlayerDraw` (`SmwCoopDrawExtraPlayer` `smw_rtl.c:1141-1167`, `CoopTile` x is `o[0] - (size&1)<<8`, i.e. +-256 around the sim camera), drawn by the port per scanline `SmwDrawCoopActorsLine` `smw_rtl.c:1637`; rescue bubble uses `bubble_x - cam` `smw_rtl.c:1602-1604` | Screen-relative. Needs a world x/y beside each captured tile to re-project. |
| Layer 1 tile streaming to VRAM | `CalculateRowOrColumnOfTilemapToUpdate` `smw_05.c:707-731` (cam/16 -8 .. +23 Map16 columns = 512 px, i.e. 64 8px columns), `UploadLevelLayer1And2Tilemaps` `smw_00.c:608` | Only affects what is in VRAM. When layer 1 is drawn from the table (below) VRAM layer 1 is not read at all. Tile *graphics* are per tileset, resident, and shared by every view. |
| Layer 2 tilemap | same, `smw_05.c:726-730`; `SmwConfigureWideLayers` limits layer 2 extra width to 112 px (`smw_rtl.c:1766-1773`) | Layer 2 *is* read from VRAM. Fine if the open world makes layer 2 a repeating backdrop (it owns that choice). |
| HDMA and IRQ | run between scanlines inside `SmwDrawPpuFrame` (`smw_rtl.c:2014-2020`: `SimpleHdma_DoLine` x3, `SmwVectorIRQ()`) | They write PPU registers and **can write `g_ram`**. `draw_ppu_frame` is called once per simulation step, rollback steps included (`main.c:1119`, comment at `main.c:1117-1118`). So the draw pass is part of the simulation. Never run it twice. |
| Bounce/extended/cluster/score sprites | `smw_01.c:4578-4590` etc. use `r7 = xpos - cam` bytes | Each is another OAM writer to audit (ticket 5 below). |

Nothing else is camera dependent in collision or block code: those read the level table directly
(`blocks_map16_table_*`, `SmwReadForegroundBlock` `smw_rtl.c:96`).

## 2. Is the PPU render a pure function, and does the VRAM exist?

`ppu_runLine` (`ppu.c:104-155`) reads only the `Ppu` struct (VRAM, OAM, CGRAM, registers) and writes the render
buffer. It is almost pure, with three catches:

1. It mutates the `Ppu` struct: `evenFrame` toggles at line 0 (`ppu.c:122`), `rangeOver`/`timeOver`, `lineHasSprites`,
   `objBuffer`, brightness cache. Fix: run on a scratch copy, `ppu_copy` (`ppu.c:31`), which keeps the destination's
   render buffer and viewport. The experiment does exactly this.
2. Registers change per scanline through HDMA and the IRQ (`smw_rtl.c:2014-2020`). A second pass over the final
   registers is wrong for any level that uses them (status bar split, tide, window HDMA). Fix: during the real pass
   record the few registers those touch (BGnHOFS/VOFS, window, colour math) per line (225 entries), and replay them
   in the view pass. Do not call `SmwVectorIRQ`/HDMA again.
3. Sprite evaluation (`ppu_evaluateSprites` `ppu.c:953`) reads `wideSpriteX` through a slot check
   (`ppu.c:986-995`): `matchesSlot = (uint8)wideX == rawX && ...`. A re-projected x breaks the check, so the check
   needs a "view delta" parameter or the OAM low byte must be rewritten with it.

**Layer 1 does not need the VRAM tilemap.** `fullWorldForeground` + `wideForegroundTile` make
`PpuDrawBackgrounds` skip the VRAM layer 1 draw (`ppu.c:750-757`) and sample the level table per tile via
`SmwWideForegroundTile` (`smw_rtl.c:1693-1727`), then fetch the 8x8 from the Map16 tile data. This is switched on in
co-op rooms that can zoom (`smw_rtl.c:1749-1757`), and `ppu_drawWorldRow` (`ppu.c:158-176`) already re-renders rows
outside the normal frame with sprites. So the VRAM that "only has 64 columns around the sim camera" is not needed
for layer 1: the level table holds the whole 8192 px window (512 columns, `ow_world.h:9-12`). One limit:
`SmwWideForegroundTile` resolves the horizontal scroll against the level camera (`smw_rtl.c:1693-1697`:
`world_x = camera_x + ((scroll - camera_x + 256) & 511) - 256 + screen_x`), which is only right while
|scroll - sim camera| < 256. A view further away needs the view camera passed in explicitly, a one-line change.

Layer 3 (HUD) is fixed-position and is drawn by the same code (the co-op HUD is already captured into
`hudCapture`, set in `SmwDrawPpuFrame` `smw_rtl.c:1971-1976`). It is unaffected by a view camera.

### Experiment (committed separately: `530350e`)

`SMW_VIEWDX=n ./smw --open-world 1`: at frame 600 in a level, copy the PPU to a scratch `Ppu`, force the wide
foreground (level table) path, set `hScroll[0] += n`, run lines 0..224 into a private 256x224 buffer, and write
`/private/tmp/ow023-view-<n>.ppm` (once for 0, once for n). Nothing the game reads is touched. (The image files are
not committed: they are ROM derived.)

Result with `n = 128` (camera x 116, `hScroll0` 116, mode 1):

- `/private/tmp/ow023-view-0.ppm` and `/private/tmp/ow023-view-128.ppm`; side by side as
  `/private/tmp/ow023-view-compare.png` (left dx=0, right dx=128).
- Terrain is correct and shifted by exactly 128 px: a one tile step that sits at x=134 at dx=0 sits at x=6 at
  dx=128. 24,039 of the 28,672 pixels in the overlap (columns 128..255 of the dx=0 image against columns 0..127 of the
  dx=128 image) are identical; the difference is Mario, who is an OAM sprite, and layer 2 clouds, whose scroll
  I did not shift (both as predicted in section 1).
- Mario stays at the same screen position in both images, proving that sprites are NOT re-projected by moving the
  scroll registers: the sprite pass needs the work in tickets 4 and 5.
- Not run: a dx of 256 or more, which the wrap in `SmwWideForegroundTile` would get wrong (read from the code
  above); no HDMA/IRQ level; no vertical offset.

## 3. The three options

| | A. Render-only: patched scroll plus extra tiles | B. Second PPU per view | C. Per-player simulation cameras |
|---|---|---|---|
| What | After the real frame, run a scratch PPU copy with view scroll, layer 1 from the table, layer 2 recomputed, sprites re-projected. | Keep a second persistent PPU (own VRAM) per view, fed by a port-side tile upload from the level table, OAM re-projected into it. | Camera, scroll state and `0x45-0x55` per player, in the per-player context; sprites cull, spawn and draw against every camera. |
| In `g_ram`/hash/snapshot | No. Local only. | No (a second PPU must be excluded from `TransferRollbackState` `common_rtl.c:532-548`, or it bloats snapshots and needs the draw to run on rollback steps). | Yes, all of it. About 510 reference sites, each of the three `SubOffscreen` banks and every OAM writer need a camera loop. |
| Rollback impact | None to the simulation, so no new hash surface. Cost: the view pass must run only for the frame that is presented, not for every rollback step (the current draw runs every step, `main.c:1119`). | Same, plus keeping the second VRAM in step across a rollback (re-upload after a load). | New state in every snapshot and hash; sprite order and cull decisions become input-dependent in more places. Worst desync risk. |
| Determinism | Perfect: each client may pick any camera, as long as nothing reads it back. Enforce with a test: hash identical with the view pass on and off, and with different view cameras on two instances. | Same as A. | Needs every camera input identical on both machines. |
| Fixes "no sprites far from sim camera" | **No**, unless the activity region is widened (A+) | No (same OAM) | Yes, by construction, at the cost above |
| Cost | Small: second pass about the size of the experiment (42 lines) plus per-line register replay | Medium: persistent second PPU, upload code, lifetime management; buys nothing A does not, because layer 1 needs no VRAM | Very large; also N draws per frame |

Why plain A is not enough: sprites and the tiles of players exist only for about -160..+416 px of the sim camera
(`smw_01.c:3055`, `smw_rtl.h:135`, `smw_rtl.c:81-87`), so a view centred on player P has sprites only if
P is within roughly -32..+288 px of the sim camera. That is barely more than today. In practice the sim camera
already sits near the leader (`smw_rtl.c:1238`), so a trailing player's own view would have terrain and no enemies.

**A+ = A plus a union activity region.** In open-world mode replace the "near the camera" tests with "near any
player's view window": `SmwUsesWideSpriteRange`/`SmwSpriteInWideRange` (`smw_rtl.c:75,89`), the three
`SubOffscreen` banks and `GetDrawInfo` (`smw_01.c:3055`). This changes simulation behaviour but not the camera,
the sim camera is still one shared value, and the inputs (player positions) are already in `g_ram`, so both peers
compute the same region. Level sprite loading is already bypassed (`smw_02.c:3062`). The 12 normal sprite slots
and 128 OAM entries stay a hard budget shared by all players, so the spawner in phase 4 must cap per-window spawns
(PLAN 2.6 already says this). It is also what keeps sprites alive near a player who is off the sim camera.

## 4. Recommendation

**Option A+.** Do not build B (a second persistent PPU buys nothing once layer 1 is drawn from the table) and do not
build C (about 510 sites and a hash surface for what is a presentation feature). Keep the tether/leash (current
co-op bubble `kCoopStragglerGap` `smw_rtl.c:105`) as a fallback if the activity region proves too costly: with a
leash of about 384 px one camera suffices and none of this is needed.

Design constraints to state in the build tickets:

- The view camera is a local variable outside `g_ram`, smoothed in the draw path, never read by simulation code.
  Add a test that hashes `g_ram` with view on and off.
- The view pass must run once per presented frame, from the frame's final state, with per-line register replay. Not
  inside the HDMA/IRQ loop, and not on rollback steps.
- The simulation camera stays what `SmwLocalCoopCameraFocus` computes (shared, loose). It must still be inside the
  world window, because `HandleStandardLevelCameraScroll` and the player clamp depend on it.
- Vertical: sprites have no wide Y, and tiles beyond the sim camera's 256 px are hidden (`smw_01.c:3064-3084`). The
  window is only 27 rows (432 px, `ow_world.h:12`), so first scope = horizontal view offset only, clamped so the view
  stays within the sim camera's vertical band; a free vertical camera is a later ticket.

## 5. Ticket breakdown

1. **Open world counts as a co-op room** (small). Make `SmwLocalCoopRoom`-style edges/lowest-Y/focus apply in
   open-world mode so players can separate; confirm in a two-instance run that the sim camera follows the focus.
   Accept: players 600 px apart can both move; hash test unchanged.
2. **View pass plumbing** (medium; promote the experiment). `OwView` (local, not in `g_ram`); scratch PPU created
   once; per-line register capture and replay; `SmwWideForegroundTile` takes the view camera instead of
   `hScroll[0]`. Output goes to the real frame buffer. Accept: view offset 0 equals the normal render pixel for
   pixel (needs the frame dump tool, ticket 013); +128 and +600 match a table render done by hand.
3. **Layer 2/3 and HUD in the view pass** (small). L2 scroll from the view camera by the same ratio as
   `smw_00.c:6376-6385`; HUD unchanged. Accept: parallax background moves with the view camera.
4. **Union activity region** (medium). Replace camera-based alive/cull in `SmwSpriteInWideRange`, the three
   `SubOffscreen` banks and `GetDrawInfo` with a union of player windows (new small function used by all). Accept:
   an enemy 900 px from the sim camera but 100 px from player 2 stays alive and has OAM tiles; hash and rollback
   tests pass.
5. **Sprite and player re-projection** (large, the real work). `wideSpriteX` for every OAM writer (audit
   extended, cluster, bounce, score, Yoshi, carried), new `wideSpriteY`, fix `matchesSlot` in `ppu.c:990`, give
   `CoopTile`/rescue bubble a world position, and apply `-view_delta` at draw. Accept: a second player 600 px
   away is drawn in the right place in the first player's view and vice versa.
6. **Determinism and rollback tests** (small, before 5 is merged). `SMW_OW_SELFCHECK`-style test with two
   instances at different view cameras: equal `g_ram` hashes over a rollback-heavy scripted run. Skip the view pass
   on rollback steps and assert it.
7. **Performance check** (small). Cost of the scratch PPU copy (struct includes 64 KB VRAM and line buffers) and a
   second pass per presented frame at 2x render scale (`main.c:370`).
8. **Vertical view offset** (later, optional). Wide Y plus the 27 row window.

## 6. Open risks

- Sprite/OAM audit (ticket 5) is long-tailed: any OAM writer that stores an 8 bit relative x without a wide twin
  will show a sprite at the wrong place or not at all in a shifted view.
- The 12 sprite slots and 128 OAM entries are shared; two far apart players will thin each other's enemy density.
- HDMA levels (tide, window, gradient) are untested here; the open world will probably use few, but per-line
  replay must be checked on one.
- `draw_ppu_frame` mutating `g_ram` through the IRQ (`smw_rtl.c:2019`) is an existing hazard, not new; just never
  call it twice per step.
- The experiment ran a single-process, single-player level, not online, and no screenshots of a networked pair.
