# S10 spike: in-game zoom out for the open world (ticket 091)

Status: done. Branch `ow/091-spike-zoom`, code commit `e442a0e`. Cites are `src/` at that commit. Frame dumps are in
`/private/tmp/ow091/` and are never committed.

## Answer in one paragraph

Yes, and it is cheap, because the port already has most of it. With `SMW_OW_ZOOM=75|66|50` the open world is drawn at
that percent of its size by reusing the co-op zoom (extra scanlines above and below, layer 1 sampled straight from the
level table, sharp-bilinear resample). It is **render only**: the simulation self-check with zoom on gives 0
mismatches, the sprite log is identical with zoom on and off, and with zoom off a frame dump is byte-identical to the
base. 50% is pixel perfect and looks best, 75% and 66% show uneven pixel sizes unless the buffer is rendered at a
higher integer scale. The real limits are about **sprites vertically** (none are drawn more than about 16 px above or
about 244 px below the native screen, so a 50% view has 96 px of sky and 80 px of ground with no enemies) and
**wider framings** (16:9 and 21:9 run out of columns at 66% and 50%). The horizontal active range (-160..416 px)
already covers every level. Fixing the vertical band is a small simulation change that must be a room constant, and
it is the only thing zoom needs from the simulation.

## What was built (prototype)

| Piece | Where | Note |
|---|---|---|
| `SmwOwZoomPct()` reads `SMW_OW_ZOOM` (75, 66, 50, else 100 = off) | `smw_rtl.c` `SmwOwZoomPct` | Once, at first use. |
| `SmwOwZoomRoom()`: open world, in a level, `SmwCoopCanZoom()` | `smw_rtl.c` | Does not touch `SmwLocalCoopRoom()`, so no co-op rule (camera focus, edge clamp, bubble) is turned on. |
| Zoom in rows per side: `224 * (100 - pct) * 256 / (2 * pct)` (Q8) | `SmwLocalCoopZoomQ8` | 50% = 112 rows, 66% = 57.7, 75% = 37.3. No easing yet. |
| Extra row buffer 16 -> 128 rows per side (614 KB, was 77 KB) | `kLocalCoopExtraRowsMax` | Co-op keeps its 16 row cap (`kLocalCoopZoomRows`). |
| Layer 1 from the table for the whole view | `SmwConfigureWideLayers`: `coop_room = SmwLocalCoopRoom() \|\| SmwOwZoomRoom()` | Sets `wideForegroundTile` and `fullWorldForeground`. |
| Signed world Y for rows far above the screen | `SmwWideForegroundTile` | Co-op wraps `y &= 511`, which for 112 rows above the top of the table would show the bottom of the world. Now resolved against the camera Y, and `y < 0` is empty. |
| Viewport width and 2x buffer | `main.c` `RtlDrawPpuFrame`, `DrawPpuFrameWithPerf`, `CopyPpuPixels` | Same path as co-op: `render_scale` 2, `CopyCoopPixels`. |
| Frame dump of the whole buffer | `frame_dump.c`: `SMW_SHOT_FULL=1` | Without it the dump samples every 2nd pixel of the 2x buffer. |
| Timing | `main.c`: `SMW_OW_ZOOM_TIME=1` | Mean ms in `RtlDrawPpuFrame` per 600 frames. |
| Sprite probes | `ow_shift.c`, `SMW_OW_SHIFT_TEST=1 SMW_OW_SHIFT_SCENE=3\|4\|5` | 3: Boos from 132 px above to 132 px below Mario. 4: Boos from 224 px below the camera top. 5: Goombas left of the camera. |

The HUD (hotbar and hearts) is drawn by `OwHudDraw` after the resample, so it stays full size with no change.
`hudCapture` is unused in the open world (no status bar).

## Layers

- **Layer 2 scales with the world.** It is drawn in the same PPU pass with the same scroll registers and then resampled
  together with layer 1, so the parallax ratio is unchanged and the backdrop gets smaller too. It does not stay put.
  A zoomed view just shows more of it.
- At the test level (a picture-type layer 2, `wideLeft[1]` = full extra) the clouds fill the whole 512 px at 50%.
  Not tested: object-type layer 2 modes, where `SmwConfigureWideLayers` caps the extra width at 112 px
  (the `streamed` cap in `SmwConfigureWideLayers`), 16 px short of the 128 a 50% view needs. The open world owns its backdrop, so
  this goes away if the open-world level uses a picture layer 2 or a repeating one.
- The layer 2 tilemap is 256 px tall and wraps. Below the bottom of the 27-row world the view shows a repeat of the
  backdrop (the teal grid at the bottom of `/private/tmp/ow091/z50_200.png`). It looks wrong. Fix: draw nothing, or a
  fill colour, below the world, or let the vertical re-base (S5) make the world taller than any view.

## Sprites

Facts from the code, checked with the probe scenes:

- **Horizontal, simulation:** offline `SmwUsesWideSpriteRange()` is true in a level, so sprites live from -160 to 416
  px of the camera (`kSmwWideSpriteMargin` 160, `smw_rtl.c:75-95`, `GetDrawInfo` at `smw_01.c:3050`, the three
  `SubOffscreen` banks). Probe 5: a Goomba at rel x -127 is still status 8, one at -168 is erased.
  A 50% view is -128..384, inside it. **No horizontal change is needed at any level.**
- **Vertical, simulation:** erasing is by world Y only (`smw_01.c:3708-3711`: erase outside about -80..432), not by the
  camera. So no sprite despawns or freezes because of zoom.
- **Vertical, drawing:** `GetDrawInfo` sets `spr_yoffscreen_flag` when `Y + offset - camY >= 256` as unsigned
  (`smw_01.c:3064-3066`), and `GenericGFXRtMoveTileOffscreenVertically` hides the tile (`smw_01.c:3079-3084`). OAM Y is
  one byte. So tiles exist only for sprite Y from about -16 to about 244 relative to the camera top.
  Probe 4 at 50% (`/private/tmp/ow091/boob50.png`): Boos at rel y 223, 231, 239 are drawn, those at 247 and beyond have
  `yoff 1` and are not. Probe 3 at 50% (`boo50.png`): nothing is drawn above the native top edge.
- **Freeze:** sprite code that tests `spr_xoffscreen_flag` (about 38 uses in `smw_00..03.c`) tests the native 256 px
  screen, so a sprite in the zoomed margin can be "offscreen" to its own code and not move, exactly as at the edge of a
  widescreen picture today. That is existing behaviour and the same at every zoom. Not measured per sprite kind.

Vertical gap in the view (rows with terrain but no sprites), from the rule above:

| Zoom | View rel Y | Empty above | Empty below |
|---|---|---|---|
| 75% | -37..261 | about 21 px | about 17 px |
| 66% | -58..282 | about 42 px | about 38 px |
| 50% | -112..336 | about 96 px | about 92 px |

(The measured cut-offs were 247 px at the bottom and the native top edge; the table uses -16 and 244 as the rule.)

**Proposed deterministic active range** (a room constant, identical for every player and independent of the local zoom):

- X: keep -160..416. It already covers 50%.
- Y: draw window rel Y -144..368, i.e. the 50% view (-112..336) plus 32 px of margin, in the open world only.
  Implemented as: `GetDrawInfo` tests `ty` against that window instead of 0..255, and OAM gets a 16-bit Y twin
  (`wideSpriteY[128]`, beside `wideSpriteX`) so the port can place tiles above and below the byte range.
  `spr_yoffscreen_flag` is in `g_ram`, so this is hashed and must be on for everyone, not per player.
- All integer, no per-player input. It uses `mirror_current_layer1_ypos`, which is already shared.
- Caveat: `wideSpriteX` is only written at four draw sites (`smw_01.c:2655,2757,4590,5763`), not by every sprite draw
  routine, so a Y twin will have the same coverage hole. Auditing the draw routines is the largest part of the work.
  Player tiles (`SmwCoopDrawExtraPlayer`) and bounce/extended/cluster sprites are separate writers (S4 section 1).

## Pixel art

Frames: `/private/tmp/ow091/zoo{100,75,66,50}.png` (256x224 for 100%, 512x448 for the zoomed levels, a zoo of sprites),
and the side by side crop `/private/tmp/ow091/cmp_crops.png` (100 top left, 75 top right, 66 bottom left, 50 bottom
right, same part of the world).

| Zoom | Output px per source px (2x buffer) | Look |
|---|---|---|
| 50% | 1.0 exactly | Perfect: every source pixel is one output pixel, no blend. |
| 75% | 1.5 | Pixels alternate 1 and 2 wide. Visible unevenness on the grass edge, soft vertical lines. |
| 66% | 1.32 | Mostly 1 wide with a 2 wide pixel every third. Slightly softer than 75%. Worst of the three. |

Sharp bilinear keeps it far better than plain bilinear, but a non-integer ratio cannot be clean in a 2x buffer.
Proposal (not built, not measured): render the buffer at the integer scale that makes the ratio whole. 75% needs 4x
(3 output px per source px), 66.7% needs 3x (2 px), 50% needs 2x or 1x. Cost is a larger resample target (1024x896 at
4x). Recommended levels to offer: **100, 75 (at 4x), 66.7 (at 3x) and 50**. If the extra render scales are not built,
offer only **100 and 50**, plus 75 as "soft". Use 66.7 rather than 66 (a clean 2/3).

## Wider framings

The PPU buffer is 172 columns each side (`kPpuExtraLeftRight`, 600 px). The view needs `(width / zoom - 256) / 2`:

| Framing (width) | 75% | 66% | 50% |
|---|---|---|---|
| Original (256) | 43 ok | 66 ok | 128 ok |
| 16:9 (398) | 137 ok | 173 (1 short) | 270 no |
| 21:9 (524) | 221 no | 269 no | 396 no |

Evidence for a miss: `/private/tmp/ow091/f1z50.png` (16:9 at 50%): beyond 172 columns the edge pixels are stretched
(the smeared bands left and right). Options: raise `kPpuExtraLeftRight` to about 400 (every line buffer grows from 600
to about 1060 entries, cost not measured), or cap the zoom per framing, or fill the sides with the backdrop.
`/private/tmp/ow091/f2z50.png` is the 21:9 case.

## Frame time

Mac (Apple silicon, `-O2`, `SMW_OW_ZOOM_TIME=1`, `DisableFrameDelay = 1`, the `SMW_OW_WALK=1` script, 4 x 600 frames
per level). Mean ms per frame inside `RtlDrawPpuFrame` (PPU lines, extra rows, resample). It does not include the
simulation, the HUD overlay or the GPU present.

| Zoom | ms/frame (the four windows) | mean |
|---|---|---|
| 100% (1x copy) | 0.648, 0.670, 0.621, 0.584 | 0.63 |
| 75% | 2.197, 2.074, 1.923, 1.804 | 2.00 |
| 66% | 1.952, 2.434, 2.365, 2.389 | 2.29 |
| 50% | 2.508, 2.540, 2.592, 2.537 | 2.55 |

So zoom costs about 1.4 to 1.9 ms more than the native draw, of a 16.7 ms budget. The windows differ in terrain, so
the +-0.2 ms spread is partly content. Not split into PPU extra rows versus resample.

iPhone: **not measured** (no device build was run, and the Simulator runs on the Mac CPU, so it would say nothing). An
estimate: a recent iPhone core is within about 1.5x of this Mac for scalar C like this, so about 3 to 4 ms for the draw
at 50%, 20 to 25% of a 60 fps frame, on top of the simulation. Older phones (A12 and earlier) could be 2 to 3x worse.
Cheap ways to claw it back: at 50% the 2x buffer is a 1:1 copy, so `CopyCoopPixels` can be a memcpy per row, or the
PPU can render at the final resolution and the GPU can scale; both need measuring.

## Online

- **Zoom itself is render only and per player.** It adds rows and columns to the picture and resamples; it reads the
  level table and the PPU, never `g_ram` for drawing, and writes nothing the game reads. Evidence: `SMW_OW_SELFCHECK=1
  SMW_OW_ZOOM=50` gives 6 `ok` and 0 mismatches over 2400 frames; the Goomba probe prints the same positions and
  statuses at 100% and 50%. Each player may pick a different zoom.
- **What is not per player is the active range.** Making sprites visible in the extra vertical band changes
  `spr_yoffscreen_flag` (in `g_ram`), so it is simulation. It has to be the same for everyone: set it to the 50%
  window regardless of the local zoom, as proposed above. Players who do not zoom pay nothing visible (the sprites in
  the band are off their screen) except a few more sprites running the draw code.
- **Link to S4 (PLAN 2.3, view camera).** S4's Option A+ already needs a union activity region and a Y twin for OAM
  (S4 section 3, tickets 4 and 5). Zoom is one more parameter of that view camera: the view window is
  `(256 / z, 224 / z)` around the player's view centre, and the "union of the players' windows" is taken at the maximum
  zoom. So S4's activity region and this spike's vertical band are the same ticket; build them once. Zoom also removes
  the need for the offline-only trick of drawing extra rows after the frame: the view pass in S4 draws any rows
  it wants from the level table.
- The draw pass runs on rollback steps (S4 section 1, HDMA can write `g_ram`), so the extra rows must be drawn only for
  the presented frame online. Today they are drawn on every call of `SmwDrawPpuFrame`; the 2 ms is paid per replayed
  frame otherwise.
- Not tested online (no two-instance run).

## Other findings

- `ow_hud.c`'s camera-tuning lines (`SMW_OW_CAMTUNE`) are drawn at native Y and do not match a zoomed picture. Debug only.
- There is no mouse aiming in the open world yet (`ow_aim.c` is pad based). If a cursor is added, it must invert the
  zoom (screen to world), which is a one-line transform in the same place the resample is done.
- A vertical re-base (S5) is needed for a good 50%: the 27 row world is 432 px, view at 50% is 448 px, so the view
  can show past the world top or bottom (the backdrop repeat above).
- The zoom is fixed and has no easing; the co-op zoom eases 1/12 per frame. A level change should ease.

## Proposed build tickets

1. **092 Zoom setting (render).** A menu setting and a key for 100/75/66.7/50, saved with the menu config, default 100.
   Ease between levels. Read at first use today, so make it a field of the view camera. Includes the integer render
   scale for 75% (4x) and 66.7% (3x), and `CopyCoopPixels` fast path at 50%.
2. **093 World edge.** Draw a fill or the backdrop colour outside the level table (above row 0, below row 27) instead of
   a repeat; add the matching clamp for the left and right ends.
3. **094 Wide framings.** Decide between raising `kPpuExtraLeftRight` (measure the cost) and capping zoom per framing;
   the frame table above is the acceptance test.
4. **095 Sprite Y band (simulation).** Open-world draw window rel Y -144..368: `GetDrawInfo` and
   `spr_yoffscreen_flag`, `wideSpriteY[128]` twin, `ppu_evaluateSprites` and `ppu_drawWorldRow` use it. Audit every
   draw routine that writes OAM (the four `wideSpriteX` sites plus the rest). Must pass the hash run and the
   self-check at 100% and 50%. Merge with S4 tickets 4 and 5.
5. **096 Extra players, bubbles, bounce and cluster sprites in the band.** Co-op actors are captured per tile
   (`SmwCoopDrawExtraPlayer`); give them a world Y.
6. **097 Online view camera.** Zoom as a per-player view camera parameter; extra rows drawn only for the presented
   frame. Depends on S4's view pass.
7. **098 Performance.** Measure on an iPhone (and an older one); split PPU extra rows from resample; try the GPU scale
   path.

## How to reproduce

```
rm -rf saves
SMW_OW_ZOOM=50 SMW_SHOT_FULL=1 SMW_OW_WALK=1 SMW_SHOT=200:/private/tmp/ow091/z50_200.bmp:quit ./smw --open-world 1
sips -s format png /private/tmp/ow091/z50_200.bmp --out /private/tmp/ow091/z50_200.png
SMW_OW_ZOOM=50 SMW_OW_SELFCHECK=1 SMW_OW_WALK=1 SMW_SHOT=2400:/tmp/x.bmp:quit ./smw --open-world 1   # 0 mismatches
SMW_OW_ZOOM=50 SMW_OW_ZOOM_TIME=1 SMW_OW_WALK=1 SMW_SHOT=2400:/tmp/x.bmp:quit ./smw --config fast.ini --open-world 1
SMW_OW_ZOOM=50 SMW_OW_SHIFT_TEST=1 SMW_OW_SHIFT_SCENE=4 SMW_SHOT=252:/tmp/x.bmp:quit ./smw --open-world 1   # prints the Boo table
```

## Limits of this spike

- iPhone not measured. Online not run. Object-type layer 2 modes not tested. Per-sprite-kind freeze behaviour not
  measured. The 4x/3x render scales are proposals, not built. The 16:9 and 21:9 framings were only looked at, with a
  `smw-menu.cfg` written for the test and removed afterwards.
- The "no sprite above the native top" cut-off was seen at 50%; the -16 figure in the table comes from the code rule
  (`kGetDrawInfo_DATA_01A361` offsets), not a probe at that exact pixel.
