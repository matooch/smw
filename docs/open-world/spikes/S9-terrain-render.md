# S9 — Terrain render path: native or extended (ticket 066)

Claude (Sonnet), 2026-12-21. Branch `ow/066-spike-terrain-render` (= `ow/060-family-loader` + `ow/068-terrain-pack-import`).
`file:line` cites are `src/` on this branch. No ROM data and no images are committed; frame dumps are in `/private/tmp/ow066`.

## Answer in one paragraph

**Take path B, the extended layer, for open-world ground; skip A as a terrain look.** The prototype (`SMW_OW_TERRAIN=B`)
draws ground from `assets/ow_terrain.dat` with 47-frame autotiling and per-pixel dirt/stone blending. It needs about
60 lines in the PPU and the game's render glue, plus a 150-line pure module. It runs on every build target (they all
compile the same software PPU), costs about 3 ms per frame in the worst case on this Mac (about 0.1 ms with no blending,
and only seam cells blend in a real world), and cannot touch `g_ram` or the snapshot. The native path A stays as the fallback when
`ow_terrain.dat` is missing (the 057-061 families are already built and keep working), but nothing should be built to put
the generated packs into FG3/FG4: that gives 3 looks and no blending.

## 1. The hook

**Z-buffer format** (`PpuZbufType` = `uint16`, `src/snes/ppu.h:34`): bits 15-12 priority, bits 11-8 layer type (0 BG1,
1 BG2, 2 BG3, 4 sprites; colour math uses it, `ppu.c` around 925), bits 7-0 the CGRAM index. The final colour is
`cgram[z & 0xff]` in the two loops of `PpuDrawWholeLine` (`ppu.c:~905-940`), after which brightness and fade apply.

**CGRAM cannot grow.** The index is 8 bits, 16 rows × 16 colours, and all 256 entries are used (rows 8-F sprites, 4-7
global blocks, 0-3 background and ground). Widening the z-buffer to 32 bits would touch every layer's draw loop, the
sprite merge and the old PPU. The cheap alternative that works is a **direct-colour side buffer**:

- `Ppu.extColor[2][kPpuBufferWidth]` (main and sub screen), 2.4 KB, outside the snapshot (the snapshot is the tail
  from `cgram`; `ppu_saveload` is unchanged).
- A terrain pixel is written into the z-buffer as `0x80FF` (BG1, priority 0, layer type 0, low byte 0xFF) and its
  BGR555 colour into `extColor`. No native layer-1 pixel can have low 12 bits `0x0FF` (BG1 palette rows are 0-7, so its
  low byte is at most 0x7F; BG2/BG3 have layer type 1/2; sprites 4), so the marker is unambiguous even after sprites,
  layer 2 and layer 3 have overwritten pixels.
- `PPU_COLOR(ppu, sub, i)` replaces `cgram[...]` at the three lookup sites (`ppu.c:~911,923,932`). It tests
  `ppu->extTerrainRun` first, so with B off it is one pointer compare per pixel.
- Because the layer type stays 0, colour math (subscreen add, half, fixed colour), windows, mosaic and the fade
  treat terrain exactly like native BG1.

**Priority.** Terrain keeps BG1 priority 0 (0x8000), like the native ground, so sprites with priority 2-3 draw over it,
sprites with priority 0-1 behind it, and BG2 priority-1 tiles (0xB100) over it. A real implementation must carry the
Map16 priority bit (0xC000 for "in front") from the cell, which the prototype does not (it only handles ground).

**Where it hooks.** `PpuDrawWideForegroundSpan` (`ppu.c:683`) already walks layer 1 in 8-pixel chunks and asks the game
for a tile word through `ppu->wideForegroundTile`. B adds one callback before it,
`ppu->extTerrainRun(screen_x, scroll, y, n, colors)`; if it returns true the chunk is terrain and the native tile is
not drawn (transparent terrain pixels stay transparent, so the sky shows). In a mosaic block it is asked for the
anchor pixel only, so the level fade-in works. `fullWorldForeground` is set so the whole line goes through this span
code (the native BG1 draw is skipped, exactly as the co-op room does); the game renders the non-terrain cells
(pipes, coins, decoration) through the unchanged `SmwWideForegroundTile`. With B on, a no-ground frame is pixel-identical
to the native frame (proved while debugging: with the callback returning false the dump matched byte for byte).
`SmwConfigureTerrainB` (`smw_rtl.c`) switches it on per frame, after `SmwConfigureWideLayers` because that function
resets the flags in the widescreen and co-op branches.

Consequence: with B on the game always uses the new renderer (`g_new_ppu` is irrelevant, as with widescreen).

## 2. Frame time

Method: `tests/ow_terrain_render_test.c` with `OW_BENCH=1` renders a full 256×224 screen through `OwTerrainRenderRun`
(the same call the PPU makes, 8 pixels at a time), `cc -O2`, Apple Silicon Mac, 200 frames.

| Case | ms per frame |
|---|---|
| Worst case: every cell is dirt or stone at random, so all 16×14 cells blend (4 field evaluations per pixel plus rim) | 2.84-2.96 |
| Uniform dirt (autotile and palette lookup only, no blending) | 0.12 |
| Realistic: ground with one seam; only cells touching the other material blend | between the two, under 0.5 |

In the running game the frame is paced at 60 fps, so wall time cannot show a difference (1500 frames took 25.6 s with B
off and on). The 3 ms worst case is a 100× overstatement of a real screen. **iPhone estimate:** the code is scalar
integer with no SIMD, so it scales with single-thread speed; a recent A-series core is about 0.6-0.8 of this Mac, so
about 4-5 ms worst case and under 1 ms for a normal screen, in a 16.7 ms frame. Two ways to make it a non-issue if the
PPU thread is tight on a low-end Android phone: cache each blended 16×16 cell (invalidated by the 3×3 refresh of 071;
this makes the cost per frame close to the 0.12 ms case) or blend only when a cell enters the view.

## 3. Determinism

- B reads the level table (`blocks_map16_table_*` through `SmwReadForegroundBlock`) and writes nothing in `g_ram`. It
  holds no state across frames except the loaded packs; the autotile frame, the variant and the blend noise are pure
  functions of the cells and **world** coordinates (Noise(x, y) on world pixels, so camera and window re-base do not
  change a pixel).
- The new `Ppu` fields sit before the snapshot region, so neither `ppu_saveload`, the rollback snapshot nor the hash
  sees them.
- Evidence (section 5): `SMW_OW_SELFCHECK=1` walk with B on, 6 rollback replays, 0 mismatches. With B off the frame is
  byte-identical to the base binary at frame 200 and at frame 2400 of a walk.
- Caveat: the prototype takes the material from the Map16 number in the level table, which includes the family page
  (§1 "Current deviation" in TILESET_PIPELINE). B should read the material (`OwTileAt`, or its successor), so the
  look stops depending on a number in `g_ram`. That is what ticket 070 below does.

## 4. Build targets

Every target compiles the same software PPU:

| Target | How it gets `ppu.c` | Notes |
|---|---|---|
| Desktop (macOS, Linux, Windows) | `Makefile` `SRCS` globs `src/snes/*.c`; `smw.sln` | SDL or OpenGL back end only presents the finished 32-bit frame; shaders are post-process |
| Android | `android/app/jni/src/Android.mk` globs `src/*.c src/snes/*.c` | same sources |
| iOS | `ios/CMakeLists.txt` globs `src/*.c src/snes/*.c` | same sources |
| Switch | `src/platform/switch/Makefile` globs `src/snes/*.c` | same sources |

So B needs no per-platform work. The only things that do not carry over are anything that builds a frame **without**
`ppu.c` (nothing in the repo does) and the old PPU (`ppu_old.c`, only for non-widescreen non-level modes; B forces the
new one). The pack file is read from `ow_terrain.dat` or `assets/ow_terrain.dat` relative to the working directory;
the Android and iOS bundles must ship it next to `smw_assets.dat` (a build ticket below).

## 5. Prototype and evidence

Files: `src/ow_terrain_render.{c,h}` (pure: pack decode, 47-frame autotile through `OwTerrainMaskToFrame`, field and
rim port of `blend.js`), `src/snes/ppu.{c,h}` (hook), `src/smw_rtl.c` (glue), `tests/ow_terrain_render_test.c`.

What is a simplified port: families dirt (grass shares it) and stone only, no snow/sand/clay priority terms, the rim
colours are pack palette entries 2 and 4, and ores/bedrock/placed blocks are not drawn (the generator v1 level has only grass,
dirt and stone). The variant uses `Noise(tx, ty) % 3`, not the pack's own hash. Neighbours outside the window count as
solid with no look of their own. Materials are chosen by the game's own tiles (grass, dirt, stone), which gives the dirt/stone seam
at depth. The frame viewed here is the live game, not the reference explorer: a side-by-side was not done (no browser
run), so tuning against the explorer is left for 073.

Frame dumps (local only): `/private/tmp/ow066/base.png`, `off.png`, `B.png` (frame 200, seed 1) and
`basewalk.png`, `offwalk.png`, `Bwalk.png` (frame 2400, `SMW_OW_WALK=1`). B shows brown dirt with a grass edge turning to blue-grey
stone with a broken, dithered seam; the native frame shows SMW's grass and cement blocks.

## 6. Recommendation

Take B. A can show only 3 looks and no blending, B shows all 35 packs and every material pair; B costs no more than a
hundred lines in the PPU and runs everywhere the game does. Keep the native families (057-061) as the fallback for a
missing pack file and do not extend them. Risks that stay: the layer-1 callback chunking assumes the scroll and the
camera agree to 8 pixels (the prototype refuses the chunk otherwise, falling back to the native tile), and online play
must make sure both peers have the pack file (look only: a peer without it draws the native look and plays the same).

### Proposed build tickets (replace the A branch of 070)

1. **070b: B hook, productized.** Move the callback glue out of `smw_rtl.c` into `ow_render.c`; carry the Map16
   priority bit and the "in front" flag; draw ground in the co-op zoom margins; replace the env var by a setting that
   defaults on when `ow_terrain.dat` loads. Test: off/on frame hashes, selfcheck, widescreen and co-op frame dumps.
2. **070c: material table through B.** Ticket 067's material to pack, family and body table; read the material from
   `OwTileAt` (world data), not the Map16 number; biome skin from the seed (062/G13).
3. **071b: per-cell cache.** A 16×16 blended-pixel cache per visible cell, refreshed for the edited cell and its 8
   neighbours after dig/place (071) and on window re-base (069); target under 0.3 ms per frame worst case.
4. **073b: full blending.** All natural materials, priority terms and body families of `blend.js`, hard edges for
   bedrock and placed blocks, and a golden check against `sample.bin` and `masks.cjs` output (074).
5. **075b: placed blocks and background walls** through B (bench, furnace, brick, glass, 076).
6. **079: bundle `ow_terrain.dat`** in the Android and iOS builds and the desktop package; a missing file logs once
   and falls back to the native families.
7. **080: iPhone and low-end Android timing.** Run `OW_BENCH=1` and an in-game counter on device; decide if 071b is
   needed before release.
