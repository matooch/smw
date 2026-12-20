# S7 — Biome graphics in one world (ticket 057)

Claude, 2026-12-20. Branch `ow/057-spike-biome-gfx`. Prototype commit `c7e2499` (guarded by an env var, off by default).
`file:line` cites are `src/` on this branch. No ROM-derived bytes or images are committed; the frame dumps were viewed
locally. Tile and palette facts come from the local graphics atlas (`smw-work/out/graphics-atlas`, private).

## Answer in one paragraph

Option (a) works, and the prototype shows it: cave-rock ground and grassland ground in one frame, both solid. The
binding limit is **not tile space but palette rows and VRAM layout**. BG1 and BG2 can only name tiles 0x000-0x3FF, and
tiles 0x200-0x3FF are the BG1/BG2 tilemaps, so the whole picture is FG1-FG4 = 512 tiles, of which only FG3+FG4
(256 tiles) are ours. Ground needs 9 tiles per family for the pieces autotiling uses (about 45 with ledge and cliff
pieces, about 90 with slopes), so tiles are cheap. A ground tile takes its colours from one of 8 palette rows, and only
rows 1, 2 and 3 can be a ground family's own: **three looks at once**, a fourth needs a palette swap. Recommended:
build an open-world FG3/FG4 + palette set at extract time (option a), three simultaneous families, flat/cliff pieces
for all and slopes for one or two. Option (b) is cheap to execute (microseconds in this port) but cannot show two
biomes at once, so it fails exactly where the players are in different biomes or a view crosses the border.

## 1. VRAM layout of a level

### Where the port uploads
- Table `kUploadGraphicsFiles_FGAndBGGFXList[104]`: `smw_00.c:153` (4 bytes per tileset: FG1 FG2 FG3 FG4).
- `UploadGraphicsFiles` `smw_00.c:2701`: reads the list at `smw_00.c:2721` (stored reversed in `arr[3 - i]`), uploads each
  file with `UploadGraphicsFiles_UploadGFXFile` (`smw_00.c:2747`, it decompresses the file with `GraphicsDecompress`
  and expands 3bpp to 4bpp straight into `RtlGetVramAddr()`). Destinations are `kBgVramAddrs` (`smw_00.c:2724`):
  VRAM word 0x0000 FG1, 0x0800 FG2, 0x1000 FG3, 0x1800 FG4 (tile = word / 16).
- Called at every level load (`smw_00.c:1159, 1236, 1280, 1456, 2224, 2462`). Sprites go to 0x6000/0x6800/0x7000/0x7800
  (SP1-SP4) in the same function.
- There is **no separate BG file** in the stock path: layer 2 uses the same 0x000-0x1FF tiles. (The `kBgVramAddrs` entries
  0x2000/0x2800 exist only for the Lunar Magic upload hack and would overwrite the tilemaps in this port's layout.)

### VRAM map in open-world mode (measured with a scan of the live VRAM, boot level)
| Words | Content |
|---|---|
| 0x0000-0x1FFF | FG1-FG4 character data, tiles 0x000-0x1FF (BG12NBA = 0 at `smw_00.c:663`) |
| 0x2000-0x2FFF | BG1 tilemap (`BG1SC` 0x23, 64x64) |
| 0x3000-0x3FFF | BG2 tilemap (`BG2SC` 0x33) |
| 0x4000-0x4FFF | BG3 characters (`BG34NBA` 4); **empty in this level** (layer 3 not used) |
| 0x5000-0x5FFF | BG3 tilemap |
| 0x6000-0x7FFF | Sprites |

A BG1/BG2 tile word has a 10-bit tile number from a chr base of 0, so tiles above 0x1FF read the tilemaps. **There is no
free tile space in VRAM.** Moving the tilemaps would need every hard-coded 0x2000/0x3000 upload in the stock code
changed, so I did not. All new tiles must replace some of FG3/FG4.

### FG files per tileset (list index = tileset number)
| # | Name | FG1 FG2 FG3 FG4 | Ground (FG4) | Fg/bg palette index in the atlas |
|---|---|---|---|---|
| 0 | Normal 1 (grassland) | 14 17 19 15 | grass edge, slopes | 0 / 0 |
| 3 | Underground 1 (cave) | 14 17 0C 1A | cave rock | 2 / 2 |
| 9 | Underground 2 (flooded cave) | 14 17 0D 1A | same as 3 | 2 / 2 |
| 12 (C) | Cloud/Forest | 14 17 19 1F | forest trunks, clouds | 5 / 5 |
| 8 | Rope 3 (sky, bridges) | 14 17 19 16 | rock/cave ground 16 | 1 / 1 |
| 6 | Rope 2 (night garden) | 14 17 0C 16 | same FG4 as 8 | 1 / 1 |
| 5 | Ghost House 1 | 14 17 0C 07 | wooden floors | 4 / 4 |
| 1 | Castle 1 | 14 17 1B 18 | castle stone | 3 / 3 |

BG (layer 2) draws from the same VRAM tiles; the boot level's layer 2 uses FG3 tiles 0x12C-0x13B and 0x154 (hills and
bushes) and layer 1 uses only the 9 ground tiles below. The boot level is tileset 0 with fg palette 6, sky 6
(read at runtime; the atlas's "representative" palettes differ).

### Palettes (`BufferPalettesRoutines_Levels`, `smw_00.c:2831`)
| Rows (colours 2-7 unless noted) | Source |
|---|---|
| 0, 1 | background palette (`misc_bgpalette_setting`); colours 8-15 of rows 0-1 are layer 3 |
| 2, 3 | foreground palette (`misc_fgpalette_setting`, 12 colours): **row 2 is the ground**, row 3 decoration |
| 4-9 | `kGlobalPalettes_Objects`: the same in every level (? blocks, pipes, coins, cement) |
| 8-F | sprites (Mario is row 8) |

In tileset 0, layer-1 blocks use row 0 (water, 240 entries), 2, 3, 4, 5, 6 and 7 and never row 1. FG4 tiles use rows
2 (766 entries), 3, 5 and 6. Every ground piece (100, 03F, 145-14F) is row 2.

### Map16 numbers to tiles
- A Map16 block is 4 words (TL, BL, TR, BR): `YXPCCCTT TTTTTTTT` = flips, priority, palette row (bits 10-12),
  tile number (10 bits).
- Table of block pointers: `pointer_map16_tiles[512]` (`g_ram+0xFBE`), filled by `InitializeMap16Pointers`
  (`smw_05.c:421`) from a 64-byte mask (`smw_05.c:210`): a set bit takes the **common** table (bank 0x0D `0x8000`),
  a clear bit the tileset's own table (`kInitializeMap16Pointers_TilesetMap16Ptrs`, `smw_05.c:211`: Normal 1/2 and
  Cloud 0x8B70, Castle 0xBC00, Rope 0xC800, Underground 0xD400, Ghost 0xE300).
- Common blocks: 000-072, 100-106, 111-152, 16E-1FF. Tileset-specific: 073-0FF, 107-110, 153-16D.
- Every reader goes through `Lm_GetMap16RomAddr` (`lm.c:798`): the tile streaming code `Lm_CopyTilesToL1UploadBuffer`
  and friends, the wide-foreground draw `smw_rtl.c:1729`, `ow_edit.c:37`. It returns 4 words.
- **Consequence:** the ground pieces (100, 03F, 145, 148, 14B, 14C, 14D, 14E, 14F) are *common* blocks. In all eight
  tilesets above they have the **same 4 tile words**: tiles 0x180/0x182/0x183/0x184/0x190/0x192/0x193/0x194/0x195, row 2.
  The look changes only through FG4's pixels (file 15, 1A, 1F, 16, 07, 18) and the row-2 colours. Slopes (16E-1FF,
  also common) are all FG4 tiles on row 2 as well.

## 2. Option (a): an open-world tileset

### Counts (atlas Map16 json, per tileset, distinct tiles >= 0x100)
| Piece set | Tiles | Palette rows |
|---|---|---|
| Core, as autotiled by `OwAutotile` (03F, 100, 145, 148, 14B, 14C, 14D, 14E, 14F) | **9**, all FG4 | 2 |
| Ledge and cliff band (03F, 100-106, 140-16D) | 32 (grass, forest), 43 (rope), 45 (cave), 49 (castle), 51 (ghost) | 2, plus 4/5/6/7 in some |
| Slopes (16E-1D7) | 70 (the same count in every tileset) | 2 |
| Everything the tileset's blocks can show | FG4 128/128 (cave 124/128, castle 108/128); FG3 0-30 of 128 | |

FG3 (128 tiles) holds layer-1 decoration and layer-2 background art, so its free part depends on what the open world
draws on layer 2.

### How many families fit
- **Tiles:** FG4 = 128. Core only: 14 families. With the ledge/cliff band (~45): 2 families, 3 if the pieces are trimmed
  to ~40. With slopes (~90 each, since the slope art differs per family): 1 family per 128-tile slot. FG3 is
  another 128 if the biomes' decoration is also generated.
- **Palette rows:** rows 4-9 are global and used by FG1/FG2 blocks and Mario's world, so they are not ours. Row 0 is
  water. Row 1 is free for layer-1 blocks (it is the 2nd background row; the boot level's layer 2 has not been
  measured, see "unverified"). Rows 2 and 3 are the foreground palette. **Rows 1, 2, 3 = three simultaneous ground
  looks.** (A look needs 6 colours + the shared near-white colour 1.) Cave and flooded cave are one look with two
  palettes; flooded vs dry is a row choice, not tiles.
- **So:** three families at once. Core pieces (9 tiles each) fit trivially; core plus a trimmed ledge/cliff band
  (about 40 tiles) for three families is 120 of FG4's 128 tiles, so slopes (about 90 more tiles for one family) go in
  FG3's free space or are limited to grass. The layout below is the conservative version (core + band for two, core
  for the third).

### Proposed layout (the extract step builds it)
| Slot | Content | Palette row |
|---|---|---|
| FG1, FG2 | unchanged (GFX14, GFX17: global blocks) | 0, 4-7 |
| FG4 tiles 0x180-0x19F | grassland core + band (kept at the *stock numbers*, so the existing pieces and slopes keep working) | 2 |
| FG4 tiles 0x1C0-0x1DF | cave core (prototype puts it exactly here) | 3 |
| FG4 tiles 0x1E0-0x1FF | third family core (forest or castle) | 1 |
| FG4 tiles 0x1A0-0x1BF | grass slopes (stock positions, partly) | 2 |
| FG3 | decoration for the three + layer-2 backdrop tiles | 2, 3, 1 |

Map16 remap, one page per family: **family number = 0x200 + 0x100*(f-1) + (piece & 0xFF)**; the tile words are the base
piece's words with FG4 tile 0x180..0x19F moved to the family's tile range and row 2 replaced by the family row. The
prototype generates this from the base words at read time (`OwBiomeMap16Words`, `ow_level.c`), so no table is stored;
the extract step would store the same transform as data for the pieces that are *not* common (forest, sky, night,
ghost, castle have their own 073-0FF and 153-16D blocks), with explicit 4-word entries. 0x03F (fill) and 0x13F share
the low byte, which is harmless (0x13F is a pipe).

Collision: the choke point `LmHook_ModifyMap16IDForSpecialBlocks` (`lm.c:201`) remaps every family number to 0x130 (solid
cement, page 1, low byte 0x30), as it already does for 03F, 100, 145-14F. The rule is a **range test on the page
(0x200-0x2FF in the prototype)**, so adding families is a bigger range and no per-piece lists.

## 3. Prototype (the key deliverable)

`SMW_OW_BIOMEGFX=1` (with `SMW_OW_BIOMECOL=n`, window column where the cave starts, default 40; `SMW_OW_BIOMEROW=r`,
palette row, default 3).

What it does (all guarded by `OwBiomeGfx()`; unset = byte-identical game):
1. `ow_level.c: OwBiomeGfxUpload`, called at the end of `UploadGraphicsFiles` (`smw_00.c`, after the LM hook): decompress
   GFX 1A (cave FG4) into the unused VRAM at 0x4000 (via the stock `UploadGraphicsFiles_UploadGFXFile`, so it gets the
   stock 3bpp to 4bpp expansion), copy its ground tiles 0x180-0x19F to 0x1C0-0x1DF (free FG4 positions: layer 1 uses
   9 of them), and restore the old contents of 0x4000.
2. `OwBiomeGfxPalette`, called at the end of `BufferPalettesRoutines_Levels` (`smw_00.c`): the 6 colours of fg palette 2
   (the cave's: `kBufferPalettesRoutines_DATA_00ABD3[2]`) into row 3 colours 2-7.
3. `lm.c: Lm_GetMap16RomAddr`: Map16 0x200-0x2FF (open world only) returns `OwBiomeMap16Words`: the base piece's words
   with FG4 tiles 0x180-0x19F -> +0x40 and row 2 -> row 3.
4. `ow_level.c: OwLoadWindow` and `OwRetileAround`: after autotiling, ground pieces in window columns >= BIOMECOL are
   rewritten to family numbers; `OwMap16ToTile` maps family numbers back to grass/dirt (so autotile neighbours, digging
   and the store flush are unaffected).
5. `lm.c`: family numbers collide as cement (see above).

Result, viewed locally:
- `SMW_OW_BIOMEGFX=1 SMW_OW_BIOMECOL=18 SMW_SHOT=250:/private/tmp/s057/c.bmp:quit ./smw --open-world 1234` (delete
  `saves/` first): grass hills on the left with Mario standing on them, and from the screen's mid-right a block of
  grey-blue speckled cave rock with a dark top band and dark cliff edges, next to the grass, in one frame, with the
  grassland background unchanged. (First attempt uploaded the cave file at tile 0x200: the whole background filled with
  garbage tiles, because 0x2000 is the BG1 tilemap. That is how the VRAM map above was found.)
- `SMW_OW_WALK=1 ... BIOMECOL=18 SMW_SHOT=700:...`: Mario walks right across the cave terrain for 700 frames and the
  `SMW_OW_LOG` log shows no respawn, so the family pieces are solid.
- `make` has no warnings, `make test` passes.

Not covered by the prototype: slopes (tiles 0x1A0+ are not copied), set-dressing, edits in the cave region beyond
re-tiling, a window rebase (the boundary is a *window* column, so it moves on rebase; the real version keys on world
column), and sprites.

Determinism note: the palette row is written into `palettes_palette_mirror` (`g_ram`), which a rollback snapshot and a
state hash cover. With the env var set on every peer this is deterministic, but the real implementation should apply
family palettes at the PPU/CGRAM upload (render only) so graphics never reach the hash.

## 4. Option (b): swap at region boundaries

**Cost of a swap.** In this port, re-uploading FG3+FG4 (two files: decompress and 3bpp -> 4bpp into VRAM) measured about
**6 microseconds** in-process (one sample, release build), and a palette row is 12 bytes. The cost in the game is not
time; it is that **everything on screen that uses those tiles changes in the same frame**: the tilemap holds tile
numbers, not pixels, so every ground, bush and hill tile, and layer 2, repaints at once. On real SNES hardware it
would be DMA in V-blank (~5-6 KB per frame, so 8 KB of FG3+FG4 is two frames, plus palette), which is why the original
blanks the screen at a level load. A swap that is visible pops or needs a fade (8-16 frames).

**Rule "swap only when no player's view shows the boundary":** do it when the region the swap is *to* is not visible
and the region it is *from* has nobody looking at it. With one camera this needs the boundary to be off screen on both
sides: the view is 256 px (wider with widescreen), so the swap zone must be a strip at least a screen wide with the
same ground family on both ends, i.e. a *transition biome* that looks the same in both tilesets (a flat strip of plain
ground), or a fade.

**Why it breaks with per-player cameras:** one VRAM, one palette, one PPU pass per frame (S4). If player A is in the cave
and player B on the grass 100 columns away, there is no moment where both are right, the shared VRAM cannot hold both
looks, and a swap flips one player's whole screen every time the other crosses a border (or each player's own view is
wrong half the time). A single view that spans a border cannot be fixed by swapping at all. **How bad:** unusable for
online play and for co-op where players spread out; fine for a single-camera offline game with transition strips.

**A rescue worth testing later (not built):** S4's view-pass design renders each client's view on a scratch copy of the
PPU (`ppu_copy`). Each view pass could take its own FG3/FG4 + palette copy (8 KB + 64 colours of memcpy per view per
frame, microseconds), which makes option (b) free for cameras in different biomes. It still does not help a single view
that straddles two biomes, which needs (a). So (b) can extend (a) beyond three families, but it is not a substitute.

## 5. Recommendation and next tickets

**Do (a) now, with three simultaneous families, flat/cliff pieces for all of them and slopes for grass (and cave if the
budget allows). Treat (b) as a later per-view extension, not the base.** Reasons: (a) is the only option that shows
two biomes in one view; it keeps VRAM and palette identical for all views, so it is untouched by S4's camera work;
and the prototype shows the machinery is small (about 100 lines, three hooks).

Can original art replace the ROM tiles? Yes. The loader only needs, for each family, 3bpp tile data (24 bytes/tile) and the
tile slot numbers. A tool `png -> 3bpp` (the inverse of `tile_3bpp` in `dump_atlas.py`) turns drawn 8x8 tiles into that,
so original art can fill the same slots later with no code change. The prototype's source (GFX 1A) would be replaced by
the original file; commit only the original art.

### Next build tickets
1. **058 `src/ow_biome.c/.h` (pure part) + `tests/ow_biome_test.c`:** family table (`id`, Map16 page, tile offset, palette
   row), `OwBiomeMap16(family, piece)`, its inverse, and the family of a world column. Move the prototype's mapping out of
   `ow_level.c`; keep the env var as the debug switch. Tests: round trip for every piece and family, no collision with
   0x13F.
2. **059 extract step (`tools/extract_ow_tileset.py` or the existing asset extractor, ROM-derived output only in
   `smw_assets.dat`):** from the families' FG4 files copy the pieces' tiles into the layout above and write the
   per-family 4-word Map16 entries for the non-common families (forest, sky, night, ghost, castle) and the three palette
   rows. Needs a per-family piece spike (S6-style) for forest, sky and night first (BIOMES.md).
3. **060 loader (`smw_00.c` `UploadGraphicsFiles`, `ow_level.c`):** when `g_ow.active`, upload the packed FG3/FG4 and
   write the family palette rows at the CGRAM upload (not into `g_ram`) instead of the prototype's scratch-copy trick.
4. **061 collision and tile mapping (`lm.c:201`, `ow_level.c` `OwMap16ToTile`):** replace the hard-coded range with the
   family page test and a per-family piece mapping; add sprites' use of the same hook (`smw_01.c:2080`, checked by the
   walk test only for the player here).
5. **062 biome per column (`ow_level.c` `OwLoadWindow`, `OwRetileAround`, `ow_edit.c`):** family from the biome map
   (ticket 055) at world column, not window column, as a render-only overlay array so it never enters the store;
   handle the boundary piece (a cave wall against grass).
6. **063 slopes (S6-style spike):** which 70 slope tiles for grass and cave, and whether cave slopes fit beside grass in
   FG3.
7. **064 `tools/gfx_encode.py`:** original-art PNG (128x64 indexed, values 0-7) -> 3bpp tiles, plus a loader switch to
   prefer repo-committed original tiles over ROM-derived ones, per slot.
8. **065 (later) per-view palette/tile copies in S4's view pass** (the (b) extension above).

## Unverified

- Layer 2's palette rows in the boot level (row 1 is used by layer-2 hills in some levels; row 3 was safe in the prototype
  frame but its other uses, decoration and some FG4 tiles, would change colour in the cave strip).
- Tile and palette counts for tilesets 12, 8, 6, 5, 1 come from the atlas's Map16 json, not from the running game; only
  tilesets 0 (boot) and 3's file/palette were exercised.
- Sprites standing on cave ground (only Mario was walked), wall-running, the cape.
- The 6 microsecond figure is one release-build sample; the SNES DMA figures are from memory of the hardware (about
  5-6 KB per NTSC V-blank), not measured here.
- Whether co-op/online per-view passes behave as S4 describes with a per-view VRAM copy: reasoned from S4, not built.
- Window rebase: the prototype's boundary is a window column, so it jumps on rebase.
