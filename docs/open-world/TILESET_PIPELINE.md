# Terrain graphics pipeline (original pixel art)

Audited 2026-12-21. This is the permanent record of how open-world terrain art is made, checked and brought into the
game, and how agents ask for new art.

**Read this before planning or building anything visual:** a biome, material, ore, building block, decoration, slope,
background wall, liquid or terrain transition. It also applies when a request only *implies* new art, for example
"add a jungle" or "make clay look different from mud".

## 1. Three terrain layers

The engine keeps three independent layers. A change to one must not require a change to another.

| Layer | Owns | Lives in | Deterministic? |
|---|---|---|---|
| **1. World data** | Material IDs, resources, mining, placing, collision | Generator v2 (`ow_gen2.c`), edit store, level table, `OwItem` registry | Yes: simulation state, in the snapshot and hash |
| **2. Structural autotiling** | Exposed tops, sides, bottoms, inner and outer corners, variants | Render side: neighbour mask → frame | Pure function of layer 1 and world coordinates, never stored in game state |
| **3. Material blending** | Visual transitions between neighbouring solid materials | Render side: per-pixel material field | Pure function of layer 1 and world coordinates, never stored in game state |

Rules that follow from this:
- Collision, mining and placing read **only** layer 1. Layers 2 and 3 may change pixels, never the material grid.
- Layers 2 and 3 are recomputed from layer 1. After an edit, refresh the edited cell and its 8 neighbours. Neighbours
  are read by **world** coordinates, so chunk and window edges behave like any other cell.
- Visual variants come from world coordinates, so every machine draws the same picture. Even so, render state never
  enters the rollback snapshot or the hash.
- **Current deviation:** the game writes SMW Map16 numbers into the level table (`g_ram`), and the family page
  (058/061) is part of that number. That makes the look partly simulation state today. Ticket 062, which derives the
  family from the seed, keeps it deterministic. The extended render path (§7) removes the coupling.

## 2. Where things are

The graphics workspace is `/Users/bigman/Github/smw-work/` (not in the repo). Agents read it; only the graphics agent
and the owner change it.

| What | Path | Provenance |
|---|---|---|
| Generator: biome themes, autotiling, packing, 3bpp | `tools/terrain/build.py` | original |
| Generator: material artwork and registry | `tools/terrain/materials.py` | original |
| Validation and overview PNGs | `tools/terrain/check.py` | original |
| Material blending, live renderer (JS) | `tools/terrain/blend.js` | original |
| Transition mask export | `tools/terrain/masks.cjs` | original |
| World sample from the real generator | `tools/terrain/sample.c`, `sample.bin` (1024×512 material IDs, seed 1) | original (generator output) |
| Editors (sources) | `tools/terrain/editor.html`, `resources.html` | original |
| Biome theme packs (16) | `out/graphics-atlas/terrain/<biome>/` | original |
| Material and block packs (19) | `out/graphics-atlas/terrain/resources/<material>/` | original |
| Material registry | `out/graphics-atlas/terrain/resources/registry.json` | original |
| Frame lookup (C) | `out/graphics-atlas/terrain/terrain.h` | original |
| Transition masks | `out/graphics-atlas/terrain/resources/transition-masks.{bin,json,png}` | original |
| Interactive previews | `out/graphics-atlas/terrain/index.html` (biomes), `.../resources/index.html` (materials, **Blending** toggle) | original |
| Overviews | `.../terrain/overview.png`, `.../resources/overview.png`, `.../resources/comparison.png` | original |
| **SMW reference atlas** | `out/graphics-atlas/` root: `ATLAS.md`, `gfx/`, `map16/`, `palettes/`, `sprites/`, `templates/` | **ROM-derived: private** |

**Privacy boundary:**
- Everything under `out/graphics-atlas/terrain/` and `tools/terrain/` is drawn by code from original patterns.
  It may come into the repo, but only through the import ticket (068), with the owner's approval (QUESTIONS G12, approved 2026-12-21),
  and with its provenance written next to it.
- Everything else in `out/graphics-atlas/` is ROM-derived. It never goes into the repo, a PR, an upload or a shared
  file. The same goes for anything traced or recoloured from it, and for frame dumps of the running game.
- The reference explorer (`resources/index.html`) is the visual reference for intended terrain behaviour.
  Screenshots of it are original art.

## 3. What the pipeline makes

**16 biome themes.** Each is one structural look for "the ground" of a biome:

| Grassland | Forest | Sky heights | Night garden |
|---|---|---|---|
| Cave | Flooded crystal maze | Ghost cellar | Castle ruins |
| Lava cave | Mushroom grotto | Forest-root hollow | Jungle |
| Desert | Frozen tundra | Volcanic | Mushroom forest |

**15 natural materials and 4 placed blocks.** These are one pack per material, keyed by `OwMat` / `OwItem` ID (§5).

**One pack** is a folder with these files:

| File | Contents |
|---|---|
| `terrain.png` | 16 columns of 16×16 frames, 141 used: 47 configurations × 3 variants, plus 3 padding |
| `FG3.png`, `FG4.png` | Indexed 128×64 banks. FG3 holds all the art; FG4 is empty padding |
| `FG3.3bpp`, `FG4.3bpp` | Raw uncompressed SNES 3bpp, 24 bytes per 8×8 tile |
| `map16.json` | The fields below |

The fields of `map16.json`:
- `name`, `gfx`, `palette_row` (always 4), and `palette_patch`: 7 RGB colours for indices 1-7; index 0 is transparent.
- `blocks`: render ID `0x100 + frame` → 4 tile words in TL, BL, TR, BR order, each `{tile, pal, h, v}`.
- `mask_to_frame[256]`, `variant_stride` (47), `block_base` (0x100), and `used_tiles` (4-60 per pack, see below).

Tile counts per pack:
- Biome themes: 44-60.
- Natural materials: 44-60. Bedrock is 14.
- Bench and furnace: 4 each. They keep one silhouette at every mask.
- Glass: 50. Brick: 54.

**Structural autotiling** (`terrain.h`, `terrain_frame(mask, x, y)`):
- Mask bits run N, E, S, W, NE, SE, SW, NW (bit 0 to bit 7).
- A diagonal counts only when both of its sides are solid, so the 256 masks reduce to 47 configurations.
- The variant is `frame + 47 × (hash(x, y) % 3)`, using a fixed integer hash.
- Connections are by occupancy: any solid joins any solid, across materials, with no air gaps.

**Material blending** (`blend.js`, after autotiling):
- **Body families:** grass shares dirt's body, and the ores share stone's body (their inclusions keep their identity).
- **Hard edges:** bedrock and crafted blocks keep straight edges. Air edges keep the structural autotiling.
- **How a pixel is coloured:** for each native pixel, the nearest four cells vote on the material. The vote is
  weighted by distance, with deterministic two-scale offsets from world coordinates and a per-material priority. A
  broken one-pixel rim in palette colours gives contact shading.
- **Exported masks:** 56 directed pairs (8 natural body materials × 7 others) × 3 variants × 4 quadrants × 8
  neighbour configurations, as 8×8 1-bit masks.
  - The byte offset is `8*(((pair*3+variant)*4+quarter)*8+neighborBits)`. Row bytes run MSB-left, and a set bit means
    the incoming material.
  - These are **compositing inputs, not loadable 3bpp graphics**. Multi-material junctions, the exact variation and
    rim shading exist only in the live JS.

## 4. Regenerating and checking

Run from the workspace root (`/Users/bigman/Github/smw-work`). It needs Python 3 with Pillow, and Node.js on PATH
(`materials.py` calls `masks.cjs`).

```bash
python3 tools/terrain/build.py
python3 tools/terrain/materials.py
python3 tools/terrain/check.py
```

`check.py` checks:
- that the banks decode;
- that the Map16 assembles;
- all 256 masks;
- shared-edge opacity.

It also redraws `overview.png`.

To refresh the world sample after a generator change, compile against the branch that holds the current generator
(today `ow/056-set-dressing`):

```bash
src=../smw-ow-056/src
clang -O2 -I"$src" tools/terrain/sample.c "$src"/ow_gen2.c "$src"/ow_biome.c "$src"/ow_rng.c "$src"/ow_noise.c -o /tmp/terrain-sample
/tmp/terrain-sample > tools/terrain/sample.bin
```

A pack is valid when all of these hold:
- `check.py` passes.
- Every PNG is indexed with values 0-7.
- `used_tiles` ≤ 64, the budget per family slot (§6).
- Its art passes a review in the explorer: all masks, all 3 variants, and next to its blend neighbours with Blending on.
- In the repo, `tools/gfx_encode.py` (064) round-trips the bank: `in.png → .bin` equals `FG3.3bpp` byte for byte.
  This is the cross-check between the pipeline's encoder and the game's.

**Rule:** extend the generator source. Never hand-edit generated files; they are overwritten on the next build.

## 5. Reconciling with the game's definitions

### Materials and blocks (`registry.json` against `OwMat` in `ow_gen2.h` and `OwItem` in `ow_items.c`)

Mining frames are `hardness / (1 + pick tier)`, with a minimum of 2, and a hardness of 0 means the block can't be
mined (`OwDigFrames`, 037).

| ID | Material | Hardness reg / game | Min pick reg / game | Depth rows reg / gen2 | Match |
|---|---|---|---|---|---|
| 0 | Air | — | — | — | ✔ |
| 1 | Grass | 8 / 8 | none / tier 0 | surface | ✔ |
| 2 | Dirt | 8 / 8 | none / 0 | under grass | ✔ |
| 3 | Stone | 20 / 20 | none / 0 | underground | ✔ |
| 4 | Sand | 6 / 6 | none / 0 | desert surface | ✔ |
| 5 | Gravel | 10 / 10 | none / 0 | stone patches | ✔ |
| 6 | Clay | 10 / 10 | none / 0 | stone patches | ✔ |
| 7 | Mud | 8 / 8 | none / 0 | stone patches | ✔ |
| 8 | Snow | 6 / 6 | none / 0 | snowy surface | ✔ |
| 9 | Ice | 14 / 14 | none / 0 | stone patches | ✔ |
| 10 | Copper ore | 30 / 30 | none / 0 | 130-250 / 130-250 | ✔ |
| 11 | Iron ore | 40 / 40 | copper / 1 | 180-350 / 180-350 | ✔ |
| 12 | Silver ore | 50 / 50 | iron / 2 | 250-450 / 250-450 | ✔ |
| 13 | Gold ore | 60 / 60 | silver / 3 | 330-500 / 330-500 | ✔ |
| 14 | Gem | 80 / 80 | gold / 4 | 420-500 / 420-500 | ✔ |
| 15 | Bedrock | 0 / 0 | null / unmineable | 508-511 / last 4 rows | ✔ |
| 24 | Crafting bench | 15 / 15 | none / 0 | placed | ✔ |
| 25 | Furnace | 15 / 15 | none / 0 | placed | ✔ |
| 26 | Brick | 15 / 15 | none / 0 | placed | ✔ |
| 27 | Glass | 15 / 15 | none / 0 | placed | ✔ |

All values agree. The discrepancies are elsewhere:
1. **The installed game has only 4 tile IDs.** `feat/open-world` still runs the old 2,048-wide generator, which
   places air, grass, dirt and stone. `OwMat` IDs 0-3 equal `OwTile` IDs 0-3, so the scheme is compatible, but
   materials 4-15 never appear in play until generator v2 is connected (ticket 072).
2. **Placed blocks have no in-game block art:** the bench, furnace, brick and glass have Map16 0 in `OwItem`. The
   registry has the packs; the game has no render path for them (ticket 075).
3. **Different neighbour bit orders.**
   - The game's `ow_autotile.h` (044): N=1, NE=2, E=4, SE=8, S=16, SW=32, W=64, NW=128, with 13 SMW pieces.
   - The pipeline: N, E, S, W, NE, SE, SW, NW, with 47 configurations.
   - A port must convert the mask explicitly; never reinterpret the bits (ticket 069).
4. **Render IDs collide.** The packs use local render IDs 0x100-0x18C, which overlap SMW's stock Map16 (0x100,
   0x145-0x14F and others). They must be remapped to family pages; never write them into the level table as-is.
5. **Palette row 4 is taken.** The packs assume row 4, but in SMW rows 4-9 are the global object rows (? blocks,
   pipes, coins). A ground family may only use rows 1-3 (S7).
6. **Branches the registry names:**
   - `OwMat` comes from `ow/056-set-dressing`.
   - Items 24-27 come from `ow/039-craft-screen`.
   - Neither is in `feat/open-world` yet.
   - The game's item table is on the 036-042 chain, so the merge order matters (§8).

### Biome themes (pipeline) against the generator's biome map (055, `ow_biome.h`)

| Pipeline theme | Generator biome | Status |
|---|---|---|
| Grassland | `kBiomeIdPlains` (surface) | matches |
| Forest | `kBiomeIdForest` (surface) | matches |
| Sky heights | `kBiomeIdSky` (surface) | matches |
| Night garden | `kBiomeIdNight` (surface) | matches |
| Cave | `kBiomeIdUpperCaverns`, `kBiomeIdDeepCaverns` (layers) | one theme for both layers; a darker deep variant is optional |
| Flooded crystal maze | `kBiomeIdFloodedMaze` (pocket) | matches |
| Ghost cellar | `kBiomeIdGhostCellar` (pocket) | matches |
| Castle ruins | `kBiomeIdCastleRuins` (pocket) | matches |
| Lava cave | `kBiomeIdLavaCave` (pocket) | matches |
| Mushroom grotto | `kBiomeIdMushroomGrotto` (pocket) | matches |
| Forest-root hollow | `kBiomeIdRootHollow` (pocket) | matches |
| Volcanic | `kBiomeIdLavaLayer` (bottom layer) | proposed mapping; the lava layer has no theme of its own |
| Desert | plains with sand (material variant, 055) | a theme with no surface family: keep it as a plains sub-theme, or add a family (G13) |
| Frozen tundra | plains with snow and ice (variant) | same as desert |
| Jungle | none | art ahead of the generator (G13) |
| Mushroom forest | none (the surface counterpart of the grotto) | art ahead of the generator (G13) |

**Themes against materials: an open decision (G13).** A biome theme and a material pack can both claim the same
cell; for example, stone in a cave could draw with the "Cave" theme or the "Stone" material pack. Proposed rule:
- The **material pack** is the default look of the material everywhere.
- A **biome theme** reskins only the *body* materials of its region: dirt in the surface band, stone underground.
- Ores, placed blocks and bedrock always use their own pack.

This keeps the layers independent: layer 1 has the material, the biome map from the seed picks the skin, and layer 2
draws.

## 6. Compatibility with the engine as built

| Work | Branch | What it gives the pipeline |
|---|---|---|
| 044, 046: SMW-piece autotiling | `ow/046-autotile-game` | Re-tile after an edit (`OwRetileAround`), but with 13 SMW pieces rather than 47 configurations |
| 057: spike, biome graphics (S7) | `ow/057-spike-biome-gfx` | The VRAM and palette budget; the prototype for a second family |
| 058: family table | `ow/058-family-table` | Map16 page per family and the tile-word transform. It needs to grow from 13 pieces to 141 frames per family |
| 061: family collision | `ow/061-family-collision` | Family pages collide as solid. Collision is independent of the look ✔ |
| 059: build families at load time | `ow/059-family-extract` | Builds the tile and palette set in memory at load. Today it uses ROM-derived graphics; this becomes the generated packs |
| 060: family loader | `ow/060-family-loader` | VRAM upload and **CGRAM-only** family rows, re-applied after palette copies. Reused as is for packs |
| 064: `gfx_encode.py` | `ow/064-gfx-encode` | PNG ↔ 3bpp, the same format as the packs' `.3bpp` |
| 062: family per column | written, not started | Needs the biome-to-theme rule (G13) |
| 063: slopes spike | written, not started | The packs have no slopes yet |

**The native SNES budget (S7):**
- Only FG3 and FG4 are free: 256 tiles. FG1 and FG2 hold the global blocks.
- Only palette rows 1-3 can belong to a ground family.
- A structural pack needs ≤ 60 tiles and 1 row (7 colours).

So natively, **at most 3 looks can be on screen at once**, and the game can use at most 4 packs per load. That holds
if the families take over FG3, which today holds SMW's grassland decoration.

**The engine side is a software PPU:**
- The port renders with `src/snes/ppu.c`: VRAM is 64 KB (`vram[0x8000]` words) and CGRAM 256 entries. The final
  colour is looked up through the low 8 bits of a z-buffer entry.
- Layer 1 already has a C callback, `ppu->wideForegroundTile` (`ppu.c:693`, set in `smw_rtl.c:1761`). It draws
  widescreen margins from game-supplied tile words.

That is the natural hook for an **extended terrain path**:
- Draw open-world layer 1 from a C-side tile cache, outside SNES VRAM, with more palette entries.
- Do per-pixel material blending there.
- The layer would only run on the native port; it is the only way to show more than 3 looks, or true blending.

Spike 066 decided: **path B, the extended renderer** (S9 on branch `ow/066-spike-terrain-render`; review in ticket 066). The native families stay only as the fallback for a missing pack file.

**Blending today:**
- **Native path:** only a few precomputed transition tiles per visible material pair fit, and they share the 3 rows.
  In practice that means one blend pair, such as dirt/stone, on screen.
- **Extended path:** per-pixel blending as in `blend.js`, cached per 16×16 cell and invalidated by the 3×3 refresh.

## 7. Integration requirements (each has a ticket in §8)

| Requirement | Ticket |
|---|---|
| Shared VRAM packing (FG3/FG4, ≤ 4 packs per load) or the extended tile cache | 066, 070 |
| Palette allocation: rows 1-3 only, CGRAM-only writes (060), the fade and flash re-apply | 070 (reuses 060) |
| Runtime graphics loading from committed pack files | 068, 070 |
| Material → graphics mapping (material, biome skin, family) | 067 |
| Dynamic updates after mining and placing (refresh 3×3) | 071 |
| Cross-chunk and cross-window neighbours (world coordinates, re-base) | 069, 071 |
| Mixed-material transitions (blending) | 073 |
| Biome transitions (skin change across a 16-32 column blend) | 062, 073 |
| Slopes and ceiling slopes | 063, then art (§10) |
| Background walls | 076 |
| Animated water and lava | 077 |
| Trees, plants, bushes and decorations (the 056 kinds) | 078 |
| Player-crafted construction materials (bench, furnace, brick, glass, and more later) | 075 |
| Collision and multiplayer determinism | Every ticket: the self-check, online 8/9, and render state kept out of the hash |
| Visual regression against the reference explorer | 074 |
| Performance during continuous digging and placing | 071, 073 |

## 8. Roadmap (priority order, after the current work)

1. **Finish and merge the open branches first.**
   - Join the 036-042 chain (items, mining, selector) with the 044/046 chain (autotile).
   - Add 049-053 (day/night, enemies), 052-056 (generator v2) and 057-061 (families).
   - This is a Claude merge task. The 064 encoder can land at any time.
2. **066:** spike, terrain render path (native versus extended). It decides 070 and 073.
3. **067:** material render table (pure). **068:** import packs as committed original assets. **069:** 47-configuration
   autotile (pure). These three can run in parallel.
4. **072:** generator v2 in the game, so all 15 materials appear.
5. **070:** packs drawn in the game, 3 looks. **071:** dynamic refresh. **075:** placed-block art.
6. **074:** visual regression harness.
7. **073:** material blending in the game, on the path 066 picks.
8. **062:** biome skin per column. **063:** slopes. **076-078:** walls, liquids, decorations.

The superseded open question: the "third family = castle stone vs original art" choice (059/060 review) is
**superseded**. Castle stone stays only as a local, ROM-derived test family. The shipped looks come from the
generated packs, so 070 replaces the ROM sources in `ow_family_gfx.c` with pack data.

## 9. Handoff contract

### Roles

| Role | Who | Owns | Never does |
|---|---|---|---|
| **Planner** | Claude (planning session) | This document, the tickets, reviews, merges into ticket branches, and the art requests in `docs/open-world/art-requests/` (plain text, committed) | Edit generated art; commit ROM-derived files |
| **Graphics agent** | A separate Claude session, or the owner | `smw-work/tools/terrain/`, the generated outputs, the explorer | Edit the game repo; use ROM pixels in generated art |
| **Implementer** | Qwen, Sonnet or Claude on one ticket | One ticket branch | Edit `smw-work`; invent art; change material IDs |

### The flow for any new visual feature

1. **Check first.** Look for an existing pack in `out/graphics-atlas/terrain/` and the registry. If one exists, skip
   to step 6.
2. **Define it.** The planner fixes the material and item IDs and the behaviour (hardness, pick, placeable,
   collision, generation depth or biome). It records them in this document's tables, and in `OwMat`/`OwItem` through
   a ticket.
3. **Request it.** The planner commits a **graphics request** (format below) as
   `docs/open-world/art-requests/NNN-name.md`, then messages the graphics agent with its path. The planner never
   writes in `smw-work`.
4. **Generate it.** The graphics agent extends the generator source, regenerates, runs `check.py`, and replies with a
   **delivery note**. The planner appends the note to the request file.
5. **Review it.** The planner (or the owner) opens the explorer and checks the art: all masks and variants, next to
   its blend neighbours with Blending on, and against the request's acceptance list.
6. **Integrate it.** An implementer ticket imports the pack (068 format), maps it (067), and checks the result in the
   game.
7. **Verify it.** Appearance (a frame dump, viewed locally), collision, mining, placing, the self-check (0
   mismatches), online 8/9 (no divergence) and the visual regression (074).

### Graphics request format (planner → graphics agent)

```markdown
# Graphics request NNN: <name>
Requested by: planner, <date>. Ticket(s) waiting on it: <NNN>.
Kind: biome theme | natural material | placed block | decoration | liquid | background wall | slope set | other

## Identity
- Material/item ID: <OwMat n | OwItem n | new: proposed n>   Name: <in-game name>
- Biome(s) / depth rows where it appears: <…>

## Behaviour (authoritative; the art must not contradict it)
- Collision: solid | platform (top only) | none (decoration) | liquid
- Hardness, minimum pick: <n>, <none|copper|iron|silver|gold>   Placeable: yes/no
- Structural autotiling: 47-blob | fixed silhouette (like the bench) | none
- Blending family (body): <own | dirt | stone | none (hard edge)>
- Blends with: <material IDs>   Edge priority vs each: <higher/lower/equal>   May overlap neighbours: yes/no
- Contact shading: yes/no   Animated: no | <frames, rate>

## Look
- Palette: ≤ 7 colours + transparent, one row; mood/reference words: <…>  (no SMW pixels; atlas may guide size only)
- Must read clearly next to: <materials/themes>; against sky colour <hex> and cave dark <hex>.

## Budget
- ≤ 60 8×8 tiles for a 47-blob pack (≤ 64 per family slot); fixed silhouettes ≤ 16.

## Acceptance
- check.py passes; registry.json entry added with the fields above; explorer shows it in all masks/variants and
  with Blending on next to: <…>.
```

### Delivery note (graphics agent → planner)

```markdown
# Delivery NNN: <name>
- Generator change: <files and functions changed in tools/terrain/>, commit/hash if the workspace is versioned
- Outputs: <out/graphics-atlas/terrain/... folders>, used_tiles=<n>, palette_patch=<7 colours>
- Registry: <diff of registry.json entries>
- Masks: <new transition pairs added, if any>
- check.py: <output summary>
- Explorer: <what to look at: coordinates or Find target>
- Known limits: <…>
```

### Implementer ticket requirements (graphics work)

Every ticket that brings art into the game:
- names the pack folders and the `registry.json` IDs it uses;
- never reads the ROM-derived atlas root;
- keeps the three layers separate (§1);
- converts the neighbour bit order explicitly (§5.3);
- remaps render IDs to family pages (§5.4) and uses palette rows 1-3 only (§5.5).

Its acceptance includes:
- a frame dump checked against the explorer at the same seed and coordinates;
- the self-check walk and online scripts 8/9;
- a test that layer-1 material IDs and collision are unchanged by the change.

## 10. Art the graphics agent should make next (priority order)

1. **Slope sets** for grassland and cave (45° and 22°, up and down, plus ceiling slopes). Wait for spike 063's piece
   list.
2. **Liquids:** water and lava, each a 4-frame animated surface plus a still body, with one transparency rule for
   water.
3. **Background walls:** dirt, stone and brick walls behind dug areas. These are a second, darker layer with no
   collision.
4. **Decorations for the 056 kinds:** bush, plant, tree trunk and canopy, ghost-cellar column, mushroom stalk and cap,
   hanging pipe, coin, ? block and turn block. Coins and blocks may keep SMW's global tiles, which are already in
   VRAM.
5. **Construction materials:** wood planks, stone brick, a door and a platform (top-only collision). These are for
   Phase 6, town building.
6. **Deep-cave and lava-layer variants:** darker Cave, and Volcanic mapped to the lava layer.
7. **Generator biomes with no theme yet,** or a decision to drop them: none today. Jungle and Mushroom forest are art
   ahead of the generator.
8. **Ore glints and item icons** (16×16 inventory icons) for all 15 materials and the 4 blocks, so the HUD can drop
   its colour-square placeholders.
