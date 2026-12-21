# Biomes and set dressing: what SMW's levels teach, and the rules for the open world

Owner request (2026-12-20): load SMW's levels and biomes, study how they are dressed and how their tiles are laid out,
and use that to design rules for the open world's biomes and set dressing. The world should feel very large, almost
infinite, with pockets of biomes underground and changes as you travel across it.

## How the reference was gathered

- **Tool:** a private copy of the Season 2 capture lab, in the session scratchpad and not committed. It has two
  additions:
  - `DUMPF` writes a level's whole Map16 table at level frame 3.
  - `PAN` moves the players right at 4 px per frame, held in the air, and takes a still every 256 px.
- **Coverage:**
  - all 95 translevels were dumped for tileset, mode and size;
  - 22 levels were photographed: grassland 15, 27, 29 and 06; forest 42 and 47; cave 2e, 3c and 33; underwater 44
    and 0a; sky and bridge 0c, 0f and 23; night garden 3d and 37; castle 07 and 25; ghost house 04, 21 and 2b.
- **Kept local:** stills and dumps show ROM graphics or come from the ROM, so they stay in the scratchpad. Only
  findings are written here (no images, no tile graphics).

## What the levels show

### Terrain families
SMW draws ground with a small set of **piece types**, and many tilesets share one numbering for them. The tileset
(graphics and palette) decides how a piece looks.

| Family | Tilesets (levels) | Ground pieces | Shape language |
|---|---|---|---|
| Grassland | 0, 7 (15, 27, 29) | page 1: 100 top, 03F fill, 145/148 top corners, 14B/14C walls; slopes in set 7 | Flat ground at the bottom. Plateaus 3–8 tiles high, often stacked or overlapping (a lower one in front of a taller one). Tall pillar ledges in YI3. Mostly flat (60–70% of columns have no step), with steps of 3–4 rows. |
| Cave / underground | 3 (2e, 3c, 33) | the same page-1 pieces plus 14D/14F inner corners and 14E bottom edges (ceilings), and many slope pieces | Ceilings as well as floors. 45° and 22° slopes on both, overhangs, lava filling basins up to a flat line, pipes from floor and ceiling. |
| Flooded cave | 9 (44, 0a) | the same page-1 set; inner corners and bottom edges are common | A maze: rock as thick as the passages, narrow 2–4 tile corridors, pillars and lone blocks, water everywhere, kelp and crystals in the background. |
| Forest | 12 (42, 47) | its own page-0 pieces (0B1–0B8, 10E) | A leaf canopy as the ceiling (scalloped edge, berries in it), trunks from floor to canopy every 5–12 tiles, and thin dirt ledges as the floor with gaps between them. |
| Sky / mushroom heights | 8 (0c, 0f, 23) | page 0 (0A2, 092, 0A3) | Mushroom-cap platforms on thin stalks of different heights, log bridges between them, a big checkered mesa with a grass rim. There is no ground below: falling is the hazard. |
| Night garden | 6 (3d, 37) | page 0/1 (074, 108, 161–163) | Mesas with dotted-grass caps at several heights, giant white flower stalks with coloured petals, hedge silhouettes in the background, beaded vine bridges. |
| Ghost house | 5 (04, 21, 2b) | 10B, 15E–160, 092 | Wooden walkways on posts in tiers, brick columns floor to ceiling, doors, rows of blocks, windows in the background. |
| Castle | 1 (07, 25) | page 1 plus castle pieces (00B, 161, 164) | Stone walls and ceiling with stepped outlines, mesh fences, arches and torches in the background, lava pits in the floor. |

### Set dressing patterns (measured where possible)
- **Floating blocks** (question, turn and used blocks) sit **4 tiles above the ground** most often (16 of 57), with
  1–3 and 5 next. They come singly (28 of 50 runs) or in rows of 4–6. A row of 5 question blocks is a signature.
- **Coins** come in rows of 2–3, or 5. They are either low (3–4 above the ground, on a running line) or high
  (15–19, as a reward for a jump, over gaps and pits).
- **Ground decoration** (bushes, small plants) sits on flat tops, and mostly in front of plateau bases. It never sits
  on a slope or an edge piece.
- **Pipes:** 2 wide, 2–6 tall, standing on ground or hanging from a ceiling, and often with an enemy plant.
- **Pillars** span a full gap: trunks floor to canopy (forest), brick columns floor to ceiling (ghost house), stalks
  from below the screen to a cap (sky).
- **Liquids** fill a basin to a flat line, never a slope or a single column: lava in caves and castles, water in the
  flooded maze.
- **Background layer:** each family has one distinctive background behind everything: hills, a canopy, stalactites,
  crystals, windows, arches. It is the strongest biome signal.
- **Enemies by family:** Koopas and Goombas on grassland, Wigglers in the forest, Boos in ghost houses, Dry Bones and
  Thwomps in castles, fish and urchins under water, Swoopers in caves.

## Rules for the open world

### World size: near-infinite across, fixed depth
- **Across: effectively unbounded.**
  - The generator is already a pure function of (seed, chunk x, chunk y). Make chunk x a full `int32` and remove the
    bedrock side walls.
  - The noise is integer and hashed, so a column a million tiles out generates exactly like column 0.
  - The practical border is ±1,000,000 columns (about 62,000 screens; a day of running to cross). Saves hold only
    the chunks someone edited.
- **Depth: fixed**, 512 rows (tunable to 1024): sky, surface band, caverns, deep layer, bedrock floor. That is
  Terraria's shape, and it keeps vertical re-base, lighting and the "deeper is harder" rule simple.
- **Unchanged:** the simulation still holds one 512 × 27 window and re-bases it (021/033). A huge world doesn't
  change the window.
- **Players spread apart:** this is a separate limit from world size. All players must stay inside one window
  (PLAN 2.8b). Until the server design gives each group its own window, the near-infinite world needs ways to
  regroup:
  - "warp to a friend" from the L+R menu;
  - a home pipe that returns to the world spawn;
  - a leash when someone reaches the window edge.

  Settle it with the 8-player work.

### Biome map
- **Surface biomes** along X: low-frequency noise picks one of the surface families for each **region of 300–900
  columns**. Transitions are 16–32 column blends where the surface height and material lerp. Each region's seed
  also varies its own parameters (hill height, plateau density, tree spacing), so two grassland regions differ.
- **Underground layers** by depth:
  - surface band (0–30 rows below the surface): dirt/stone of the surface biome;
  - upper caverns: cave family;
  - deep caverns: cave and flooded families;
  - near the bottom: lava caves.
- **Underground pockets:** Worley cells of about 80 × 60 tiles in the cavern layers. About 1 cell in 6 becomes a
  **pocket biome** with its own rules:
  - flooded crystal maze (flooded-cave rules);
  - lava cave;
  - buried ghost-house cellar (ghost-house rules: walkways, columns);
  - castle ruins (castle rules, deep only);
  - mushroom grotto (sky-family stalk platforms in a big cavern);
  - forest-root hollow (forest rules upside down: canopy as the floor).

  Pockets are deterministic from the seed and the cell, so every machine agrees.
- **Structures:** a ghost house or castle building appears on the surface about once per 2–4 regions, as a template
  with randomised length. A sky-island chain appears above some regions.

### Terrain rules per biome (generation parameters)
| Biome | Surface shape | Underground / interior | Pieces |
|---|---|---|---|
| Grassland | Mostly flat. Plateau stacks 3–8 tall, 6–24 wide, 1–3 per screen, overlapping; occasional slopes. | Dirt band 3–6, then stone. | Page-1 ground pieces (046 autotile), plus slopes later. |
| Forest | Flat thin ledges with gaps of 2–4 tiles. | A canopy band 3–5 tiles thick, 8–12 rows above the ground. Trunks every 5–12 columns. | Forest pieces (spike). |
| Sky heights | The ground drops away: mushroom caps 3–7 wide on stalks, 2–6 tiles apart, heights varying ±4; log bridges. | No dirt below the caps (the void is the hazard); a checkered mesa every 2–3 screens. | Sky pieces (spike). |
| Night garden | Mesas at 2–3 heights, flower stalks 6–12 tall, vine bridges. | Normal dirt/stone. | Night pieces (spike). |
| Cave (pocket or layer) | Floors and ceilings both autotiled. Slopes on 30% of steps. Lava fills basins below a set row. | | Page-1 pieces plus 14D/14F/14E plus slopes. |
| Flooded maze | Corridors 2–4 wide: Worley edges or a maze carve. The whole pocket is water. | | Page-1 pieces (tileset 9 look). |
| Ghost cellar / castle ruins | Template rooms: tiers of walkways, columns every 8–16, doors. | | Ghost-house / castle pieces (spike). |

### Set-dressing pass (after terrain, before the game sees the window)
A pure pass `OwDecorate(seed, chunk, materials, biome) -> decorations`. It runs after the material pass, so it is
deterministic and testable. Every decoration has an **anchor** and a **rule**:

| Anchor | Where | Examples | Rule |
|---|---|---|---|
| Ground top | air tile directly above a flat top piece (not an edge or slope) | bush, plant, flower, pipe, sign | Spacing 6–20 columns, never two in a row, never on a plateau narrower than 4. |
| Float | air 4 above flat ground (3–5 allowed) with 2 free rows above it | question block, turn block, row of 5 | 1 per 1–3 screens; a row only on flat runs of at least 8. |
| Coin line | 3–4 above flat ground, or 2 above a gap's mid-air arc | coins in 2, 3 or 5 | Over gaps and pits first, then on long flat runs. |
| Span | floor to ceiling or canopy, a full free column | trunk, brick column, stalk | Biome spacing: forest 5–12, ghost house 8–16. |
| Ceiling | air directly below a ceiling's bottom piece | hanging pipe, canopy fruit, stalactite | 1 per 1–2 screens in caves. |
| Fill | basin below a set row in a pocket | lava, water | Fills whole connected air below the line, never a single column. |

- **Ground rule:** dressing never blocks a 1-tile path. Every float or coin has the 2 rows above it free, and
  nothing sits on an edge piece.
- **Enemies:** the spawn table per biome (040) follows the family list above.
- **Background:** one per biome, from the family.

### Graphics constraint (decides what can be shown at once)
SMW loads **one tileset per level** into VRAM. Grassland, cave and flooded cave share piece numbers but look
different only because the tileset differs. A near-infinite world with players in different biomes (each with their
own camera) needs one of:
- (a) an **open-world tileset** built at extract time, with the ground graphics of several families in the four FG
  slots and a palette row per family (PLAN 2.4 option a);
- (b) a tileset swap when a region boundary is off-screen for everyone.

This needs a spike before any biome other than grassland is shown in the game. Ticket 057.

A local graphics atlas (every GFX file, the Map16 blocks per tileset and the palettes; ROM-derived, never committed)
is in `smw-work/out/graphics-atlas/` (ATLAS.md). It is the reference for 057 and for picking the set-dressing tiles
per family.

**Update (2026-12-21):** shipped biome looks come from the original pipeline, not ROM tiles. Each generator biome
maps to a theme pack, and a theme reskins only body materials; ores, placed blocks and bedrock keep their own packs.
Mapping table, open gaps (desert, tundra, jungle, mushroom forest) and the native 3-look budget:
[TILESET_PIPELINE.md §5-6](TILESET_PIPELINE.md). Transitions between materials use material blending (§3), not tile
swaps.

## Tickets
- 054: generator X unbounded (pure).
- 055: biome map with surface regions and underground pockets (pure).
- 056: set-dressing pass (pure).
- 057: spike for biome graphics in one world (Claude/Sonnet: VRAM, palettes, swap cost).

After that: per-biome piece spikes like S6 for forest, sky and night (their own pieces), and slopes for grassland and
cave.
