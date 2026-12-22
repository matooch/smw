# Open-world mode: plan

Status: planning only. Vision in [VISION.md](VISION.md); decisions in [QUESTIONS.md](QUESTIONS.md); how tickets are
run in [WORKFLOW.md](WORKFLOW.md).

## 1. What exists today (facts from the repo, Dec 2026)

### Engine
- The game is a C reimplementation of the SNES code (`src/smw_00.c` … `src/smw_0d.c`, ~42k lines, comments give the
  original ROM address, e.g. `DamagePlayer_Hurt() // 00f5b7`). It runs on a 128 KB RAM image `g_ram[0x20000]`
  (`src/common_rtl.c:21`), named by macros in `src/variables.h`.
- Rendering goes through a SNES PPU implementation (`src/snes/ppu.*`, from LakeSnes); audio through an SPC/DSP
  (`src/snes/apu.*`, `src/smw_spc_player.c`). The game writes VRAM/palettes/OAM as the SNES did.
- Lunar Magic extensions are reimplemented in `src/lm.c`: level loading (`LmHook_LoadLevel`, `LmHook_LoadLevelB`),
  custom palettes, ExAnimation, graphics upload (`LmHook_UploadGraphicsFiles`), sprite list parsing
  (`Lm_ParseLevelSpriteList`), tilemap streaming as the camera moves (`LmHook_UploadLevelLayer1And2Tilemaps`,
  `Lm_BufferTilemap_L1_*`, `LmHook_BufferScrollingTiles_L2_*`), and Map16 lookup (`Lm_GetMap16RomAddr`,
  `GetMap16RomAddr`).
- **The level tile map** is two byte planes in RAM: `blocks_map16_table_lo` at `g_ram+0xC800` and
  `blocks_map16_table_hi` at `g_ram+0x1C800` (0x3800 = 14,336 tiles each: a horizontal level is 32 screens × 16
  columns × 27 rows; Lunar Magic can make levels taller via `lm_level_height`). Each cell is a Map16 tile number.
- **Map16 definitions** (16×16 tile = four 8×8 tiles with palette/flip bits) come from the assets
  `kMap16Data`, `kMap16Data_Castle`, `_Rope`, `_Underground`, `_GhostHouse`, `_OverworldLayer1`
  (`assets/compile_resources.py:293-299`). Tile behaviour ("acts like") is per Map16 number.
- **Changing a tile at run time** is already a game feature: `GenerateTile()` (`src/smw_00.c:3135`, ROM `00beb0`) with
  27 generators in `kGenerateTile_TileGenerationPtr` writes the map and queues a VRAM update. Breaking turn blocks,
  hitting ? blocks and P-switch coins all go through it.
- **Camera**: `mirror_current_layer1_xpos` (`g_ram+0x1A`) etc. are 16-bit; scroll streaming state at `0x45-0x55`.
- **Sprites**: the classic 12 normal sprite slots (`spr_spriteid` `0x9E`, `spr_current_status` `0x14C8`, …) plus
  bounce, score, extended, cluster sprites. ~490 `Spr*` functions across `smw_01/02/03/05.c`.
- **Player damage**: `DamagePlayer_Hurt` (`00f5b7`), `DamagePlayer_Kill`, `DamagePlayer_PitFall` in `src/smw_00.c`
  around line 6231. Power-up state is `0x19` (inside the per-player range below).
- Widescreen already draws extra level tiles and loads sprites ahead of the wider view (README › Display).

### Multiplayer
- `src/smw_players.c`: each player is a copy of selected RAM ranges (`kCtxRanges`: controller, power-up, position,
  speeds, timers, Yoshi state…) swapped in/out of `g_ram` with `SmwPlayerCtxLoad/Store`; shared state (lives,
  coins, sprites, camera, level) is not copied. `kSmwMaxPlayers = 4` (`src/smw_rtl.h:7`).
  `SmwPlayerCtxSelfTest()` exists.
- `src/smw_player_setup.c`: party/character setup screen, `SmwOnlineParty/SmwOnlineSetParty` carry the mode.
- `src/coop.c` (1,790 lines, protocol 14): TCP hub with the host in the middle, lobby (`CoopLobby`), campaign files,
  reconnect, and simultaneous play (`kCoopFrameStep/Rollback/Idle`):
  - every machine runs the whole game; inputs travel as `kInputPacket` (frame, player, 12-bit pad, host APU port 2);
  - ring of 32 snapshots; a machine runs at most 12 frames past its last full input; a wrong guess →
    `RtlLoadRollbackState` + re-run;
  - `kHashPacket`: the host's FNV-1a `GameplayHash()` = `g_ram` + SRAM, every 120 confirmed frames; mismatch →
    "Game state diverged";
  - the host sends a campaign checkpoint every 600 confirmed frames.
- `src/common_rtl.c:545` `RtlSaveRollbackState/RtlLoadRollbackState`: SNES state without APU + PPU + co-op statics,
  ~300 KB, ~17 µs save / ~13 µs load on Apple silicon.
- `src/coop_discovery.c`: Bonjour advertise/find (Apple), Tailscale peers.
- `src/main.c`: `--coop-host/--coop-join/--simultaneous/--simultaneous-coop`; the frame loop calls
  `CoopNextFrame` (line ~1076) and `RtlRunFrame`.

### Assets and ports
- `assets/restool.py` + `assets/compile_resources.py` build `smw_assets.dat` from the user's ROM (graphics, Map16,
  palettes, levels, music, optionally the ROM itself). `assets/smw_assets.h` lists the asset ids.
  `assets/coop_characters.py` builds `assets/coop_characters.dat` (third-party, credited sheet) — a precedent for a
  **separate, committed, non-ROM asset file**.
- Android: `android/app/jni/src/Android.mk` globs `src/*.c` (new `.c` files in `src/` are picked up automatically).
- iOS: `ios/CMakeLists.txt` globs `src/*.c` too, plus touch controls (`src/platform/touch/`).
- No in-repo test suite or `make test` yet; play-tests and scripted-pad tests live outside the repo. Owner approved
  (2026-12-18) adding a ROM-free `make test` building `tests/*.c` — the first Phase 1 ticket.

## 2. Architecture options

### 2.1 The world map

| Option | What it is | For | Against |
|---|---|---|---|
| **A. Stream a window into the level table** (recommended) | The world lives in its own chunked store outside `g_ram`. A fixed window of it (e.g. 32 screens wide × N rows, the size the level table already holds) is copied into `blocks_map16_table_lo/hi`; when the players near the window edge, the window is re-based (tiles shifted, positions/sprites/camera offset by the same amount). | Every existing system — collision, `GenerateTile`, tile streaming to VRAM, sprites' block interaction, widescreen — keeps working unchanged. Smallest first slice. | Re-basing must move every position (players, sprites, camera, bounce/extended sprites) atomically; players far apart in co-op must fit in one window (see 2.3). |
| B. Replace the tile-map accessors | Hook every read/write of the map (`blocks_map16_table_*` users, LM pointers) to a chunk lookup. | No window limit; players can be anywhere. | Hundreds of call sites in translated code; high risk of desync and bugs; poor fit for a local model. |
| C. New engine layer | Write a fresh world/physics loop, reuse only graphics. | Total freedom. | Loses SMW physics/sprites, the main reason to build here. |

**Recommendation: A**, with B kept as a later option if the window limit hurts.

Chunk store (new code, e.g. `src/ow_world.c`):
- chunk = 16×16 tiles (one SMW screen column is 16 wide), cell = `uint16` world-tile id;
- world-tile id → (Map16 number, tileset, item drop, hardness, light) via a table in a new file, not in RAM;
- world size first target: 1,024 × 256 tiles (≈ 512 KB), larger later; edits are stored as a sparse per-chunk diff
  over the generated base so saves and network traffic stay small.

### 2.2 Generation
- Pure function `OwGenChunk(seed, cx, cy, out)` with its own integer PRNG (e.g. SplitMix64/PCG, no `rand()`, no
  floats) so every machine and platform produces identical tiles. Unit-testable in isolation.
- Layering: surface height noise → biome bands along X → caves (cellular automata or worm carving) → ores by depth →
  structures (houses, ghost house, castle) from templates.

### 2.2b Generation v2: deep, noisy, mixed (owner, 2026-12-19)
Today (Phase 1-2): one 1D surface line (`OwSurfaceRow`, linear knots), grass/dirt/stone bands, 2048 x 27 tiles. The
owner wants Terraria/Minecraft-style sprawl, which needs:
- **Size (owner, 2026-12-20): near-infinite across, fixed depth.** X is unbounded in practice (`int32` chunk columns,
  border at about ±1,000,000 columns, generated on demand, only edited chunks saved); depth stays fixed (512 rows,
  tunable). Biome regions, underground pockets and set dressing: [BIOMES.md](BIOMES.md).
- **Depth.** 27 rows is two screens: no room for caverns. The world becomes e.g. 4096 x 512 tiles (tunable), and the
  27-row SMW level table becomes a window in Y too: a **vertical re-base** shifting every Y position by whole rows, the
  mirror of 021 (QUESTIONS G6 is now answered: deep world). Spike first (S5): which Y positions exist (S2 covered X),
  whether SMW's camera/clip code tolerates Y shifts, and the shift size (the screen is 14 rows; window 27).
- **Noise library** (pure, integer, tested): hashed value noise and gradient noise in 1D/2D, fractal sums (octaves),
  domain warp, cellular/Worley for veins. Fixed-point only, identical on every platform.
- **Chunked generator:** `OwGenChunk(seed, cx, cy, out[32][32])`, layered:
  1. Surface height: fractal 1D noise, amplitude set by biome.
  2. Biome map: low-frequency noise along X (surface biomes) and depth bands (underground biomes), with blended edges.
  3. Material mix: per-biome base block plus 2D noise patches of secondary blocks (gravel, clay, sand, mud, ice…).
  4. Caves: two shapes — noodle tunnels (|noise| near 0, Minecraft) and big caverns (thresholded fractal noise,
     Terraria), density rising with depth; worm tunnels from the surface for entrances.
  5. Ores: per-ore depth range, rarity and vein size (thresholded 2D noise or Worley cells), rarer = deeper.
  6. Liquids, trees, structures (ghost house, castle, sky islands) from templates — later.
- **Edit store must scale.** `g_ow.edits` (16,384 edits, ~64 KB) is inside every rollback snapshot; a big world cannot
  work that way. Move to per-chunk diffs outside the snapshot plus a small per-frame undo journal that rollback replays,
  and save chunk diffs. Needed before the world grows.
- **Graphics budget.** Every new block needs a tile: SMW's one-tileset-per-level VRAM and 8 BG palettes cap how many
  kinds can be on screen. The open-world tileset (2.4, option a) becomes a hard dependency; budget ~40 block kinds on
  screen, palettes shared by biome. Ore = base-rock tile with colored flecks (one shared tile shape, palette per ore).
- **Block registry:** one data table (id, name, tile, palette, hardness/dig time, drop item, placeable) used by
  generation, digging, the HUD and crafting; the 3-tile enum goes away.

### 2.3 Camera, scroll and co-op spread
- Positions and the camera are 16-bit pixels (`0x1A` etc.), i.e. ≤ 4,096 tiles; the window keeps everything inside
  that range, so no widening of the original code is needed.
- Simultaneous co-op already shares one camera. Option: players are tethered to one window (leash or teleport-to-
  leader, as in the current co-op). Split screen is not supported by the engine and is out of scope.
- **Owner decision (2026-12-19): online, each player has their own camera.**
  - The difficulty: SMW's camera (`0x1A`…, scroll state `0x45-0x55`) is gameplay state in `g_ram`. It drives
    tilemap streaming to VRAM, sprite spawn and despawn, and where sprite code puts OAM entries. So it cannot simply
    differ per client.
  - Plan: keep one simulation camera that is deterministic and shared, and loose enough to hold all players. Each
    client then draws its own view camera, render-only and outside `g_ram`:
    - layer 1 is drawn from the level table around the local player;
    - sprites and players are re-projected to that camera;
    - nothing the view camera does is ever hashed or rolled back.
  - Sprites must not despawn just because they are off the simulation camera. The open world spawns its own
    sprites anyway (Phase 3).
  - This needs a spike ticket before any build ticket.
- **Owner decision (2026-12-21): players are fully independent.** No tether, no shared zone. Each player can go
  anywhere in the world at any time. This goes beyond the per-player view camera above: the plan is one simulation
  instance per zone (players far apart run in separate game states, swapped each frame; the edit store is shared).
  Spike 106 (S11) tests it. Ticket 105 (bubble on vertical spread) is dropped.
- **Owner goal (2026-12-21): a near-infinite world** that many players explore at once.
  - Ticket 107 makes it unbounded across: int32 x, a sparse chunked edit store, a rollback journal instead of copying
    the store, and region saves. Depth stays 512 rows for now.
  - Online play is capped at 4 players today (`kMaxLocalPlayers`, the co-op protocol). Going past 4 is its own
    netcode ticket.
- **In-game zoom (owner, 2026-12-21):** a setting that draws Mario and the world smaller, at levels such as 75, 66 and
  50%, with the HUD kept full size.
  - It builds on the local co-op zoom (extra rows and sharp-bilinear resampling) and the wide layer-1 drawing.
  - **Limits:** the 27-row window is 432 px, so a full 50% needs the vertical re-base. SMW's sprite active range must
    widen, identically for all players.
  - **Plan:** spike 091 (S10), then ticket 092.

### 2.4 Graphics and palettes
- Reuse SMW Map16 tiles (from the user's `smw_assets.dat`) for blocks that exist in SMW: ground of each tileset,
  turn/cement/used blocks, pipes, ice, cheese, cloud, ghost-house wood, castle stone, etc.
- SMW loads one tileset (FG/BG graphics set + palette) per level. A biome boundary inside one window needs either
  (a) a shared "open-world tileset" built from several SMW sets plus original tiles, uploaded into VRAM in place of a
  level's set, or (b) per-window tileset switching. **Recommend (a)**: a new asset built at extract time from ROM
  data (stays in `smw_assets.dat`, never committed) plus original tiles in a committed file like
  `assets/open_world_tiles.dat` (the `coop_characters.dat` precedent).
- New items, NPCs, UI and crafting icons are original art.
- **Update (2026-12-21):** terrain art now comes from an original generation pipeline in `smw-work` (16 biome themes,
  15 materials, 4 placed blocks, 47-configuration autotiling, material blending). It replaces ROM tiles for shipped
  terrain. The three layers (world data, structural autotiling, material blending), the formats, the budgets and the
  handoff contract are in [TILESET_PIPELINE.md](TILESET_PIPELINE.md); tickets 066-078.

### 2.5 Player physics, damage and power-ups
- Player physics stay as-is (SMW code, per-player contexts).
- **Health/armor:** intercept `DamagePlayer_Hurt`/`DamagePlayer_Kill` in open-world mode: subtract damage (minus
  armor) from a per-player HP value stored in a new per-player block, play the hurt flash, only call the original kill
  at 0 HP. Pits deal damage and respawn rather than kill.
- **Power-ups as equipment:** the power-up byte `0x19` is set from the equipped item every frame instead of being
  lost on hit. Cape/fire/etc. physics come for free.
- New per-player state (HP, armor, inventory, equipped) must be in the rollback snapshot and in the hash
  (see 2.7).

### 2.6 Enemies
- Reuse SMW sprites as biome enemies (12 slots is tight; spawn caps per window).
- Enemy HP: a new per-slot HP table; route stomp/fireball/cape kills through a "damage sprite" hook that only kills at
  0 HP. Each enemy family needs its hit handling checked — do it per enemy, as separate tickets.
- Spawning: deterministic, from the seed, the frame counter and the biome table, decided inside the simulated frame
  (never from wall-clock time or local RNG).

### 2.7 Netcode with a mutable world
The existing model (every machine runs the same deterministic simulation from the same inputs; rollback restores
snapshots; host hash checks) carries over if **all world state is either in the snapshot or derivable from it**.
- Block edits are not messages: they happen inside the simulation as a result of inputs, so every machine makes the
  same edit on the same frame. Nothing new needs to be sent for digging/placing.
- The world store is too big to snapshot (~512 KB+ × 32 ring slots). Use an **edit journal**: every write to the world
  store records (frame, x, y, old, new); rollback to frame F undoes journal entries newer than F. The window in
  `g_ram` is already in the snapshot.
- Inventories, HP, equipped items, NPC/town state, creep state: small structs added to the snapshot via a
  `SaveLoad` function like `SmwSimultaneousSaveLoad`.
- Hash: extend `GameplayHash()` with the open-world structs and a running checksum of the world store (updated per
  edit, XOR-based so undo is cheap).
- Joining/reconnect: a joiner needs the seed + edit diff + structs. Extend the campaign checkpoint
  (`kLevelCheckpointPacket`) with an open-world section; bump `kProtocolVersion`.
- Off-window simulation (town growth, creep, NPCs) runs on a fixed tick inside the frame so it is deterministic.

### 2.8 Headless server and drop-in joining (owner request, 2026-12-18)
Today the host is a player machine and the party is fixed in the lobby. Wanted: an always-on server people join freely.
- **Headless build:** the same binary with `--server` runs the simulation with no window, no audio output and no local
  player (SDL video/audio not initialised; PPU rendering skipped). It is the hub and the authority: its hash is the
  truth and it writes the world save.
- **Free slots:** the server keeps 4 player slots (`kSmwMaxPlayers`). An empty slot's input is "no buttons" and its
  player is inactive (not drawn, no collision). Join = the server picks a free slot at a chosen future frame F, sends
  the joiner a full state at F (rollback state + open-world structs + world diff, like today's checkpoint) and from
  F on that slot uses the joiner's inputs. Leave/disconnect = slot goes inactive at a frame the server announces.
  Slot activation is itself an event in the simulation, so every machine agrees.
- **Pacing:** the server runs at a fixed 60 Hz and never waits for a slow client beyond a cap; a client that falls
  too far behind is resynced with a fresh state.
- **Where (owner, 2026-12-18):** the owner's own machine, joined over Tailscale; public hosting later.
- **Discovery:** Bonjour and Tailscale already exist (`coop_discovery.c`); the server advertises as a normal host.
- **Not in scope yet:** accounts, public internet hosting, anti-cheat (peers are trusted, as today).

### 2.8b Eight players and custom colors (owner, 2026-12-19)
- **Goal: 8 players on one server, eventually.** Each machine runs the full simulation and draws its own player's view
  (the 023/S4 view pass), so rendering scales fine. The real limits, in order:
  1. **Spread:** the simulation holds one 512-column window and every player must be inside it. Eight explorers will not
     stay together. Needs either per-group windows or a server-authoritative world where clients get the area near
     them (Phase 2b design decision; settle it before building `--server`).
  2. **Player count:** `kSmwMaxPlayers` and every `[4]` array (contexts, `g_ow.inv`, `hp`, save format, protocol).
     Mechanical; do it once, with the save format and protocol bumped together.
  3. **Rollback cost:** 7 remote inputs to predict; one late player makes everyone re-simulate. Fine on LAN/Tailscale,
     worse on the open internet. A server that paces input (2.8) helps.
  4. **SMW limits:** 12 sprite slots and the OAM budget; 8 Marios plus enemies will flicker. Players may need to be
     drawn by the port outside OAM (like the HUD).
- **Custom colors:** each player picks the colors of their character's outfit (Mario's hat/shirt and overalls, Toad's
  blue parts, etc.). No shader or generated mask is needed: the port already draws each co-op player with its own
  palette, replacing colors 6-15 (`smw_rtl.c`, the character palette code near "palette replaces colors 6-15"). The
  palette index *is* the mask. A color picker edits named groups of those entries (e.g. "shirt" = the indices the hat
  and shirt use, in normal and fire palettes), with shade steps generated from the picked color. Colors are cosmetic:
  sent once in the join/lobby info, never part of the simulation or its hash. Fire/cape/star palettes and the cape's
  remapped yellow need a rule each.

### 2.9 Saves
- One world file per world: header (magic, version, seed, world size, play time), per-chunk edit diffs (RLE), player
  records (by slot), town/NPC/creep state. Written atomically (temp + rename, as `ReplaceCampaign` in `coop.c`).
- Online: the host's file is authoritative; the existing campaign mechanism carries it.
- Location: alongside campaigns (`/campaigns/` and `/saves/` are git-ignored already); add `/worlds/` to `.gitignore`.

## 3. Risks and unknowns

| Risk | Impact | Mitigation |
|---|---|---|
| **Legal: Nintendo assets** | Repo is public. | ROM-derived data is only built at extract time into `smw_assets.dat`, never committed. New tiles, sprites, NPCs, items, UI and music are original and their source files are licensed for the repo. Pre-commit check rejects `*.sfc`, `*.smc`, `smw_assets.dat`, AppImages, `android/smw.apk.zip`. |
| Legal: names and characters | Using Nintendo characters/names for new content (town NPCs, the antagonist) in a public build. | Recommend original designs and names for new characters and the mode itself; ROM sprites appear only via the user's own extracted assets. Owner decision — QUESTIONS L1. |
| Window re-base misses a position variable | Sprites teleport, desync. | Phase 1 spike lists every positional RAM table; debug key forces re-base every N frames; hash test. |
| Translated code assumes level-format limits (screen counts, LM pointers) | Crashes at window edges. | Keep window ≤ the largest legal level size; spike first. |
| Determinism (floats, `rand()`, iteration order, uninitialised memory, platform differences) | Online desync. | Integer-only world code; scripted 2-instance hash test per ticket that touches simulation (WORKFLOW §6). |
| Rollback cost grows | Frame drops on phones. | Journal, not snapshots; measure with `SMW_COOP_STATS=1`. |
| 12 sprite slots | Few enemies on screen. | Spawn caps; later, more slots is its own project. |
| Tileset/palette limits per window | Biome borders look wrong. | Shared open-world tileset (2.4). |
| Local model drift on large tasks | Broken builds. | Small tickets, Claude review (WORKFLOW). |

## 4. Roadmap

Each phase ends playable. Tickets are cut per phase when it starts (WORKFLOW §2). "2P" means local simultaneous;
"online" means two instances over `--coop-host --simultaneous` on one machine.

### Phase 0 — Spikes (answers the unknowns, throwaway allowed)
- S1: Load a hand-made generated tile array into the level table through `LmHook_LoadLevel` and play it.
- S2: List every RAM table holding a world X/Y position (players, 12 sprites, bounce, extended, cluster, score,
  minor-extended, camera, layer 2) for re-basing.
- S3: Check which Map16 tiles from which tilesets can coexist in one VRAM upload.
**Accept:** a written note per spike in `docs/open-world/spikes/`; S1 runs on macOS.

### Phase 1 — Smallest playable slice ([tickets](tickets/README.md))
One seeded overworld region (one window, no re-basing), dig and place blocks, two players.
- `--open-world SEED` (and a menu entry later) starts the mode.
- `OwGenChunk` makes surface + dirt + stone from the seed.
- Controls (owner decision): B jump, A spin jump, Y run/grab as in SMW. **X** toward a solid tile digs it (via
  `GenerateTile`), toward an empty tile places the selected hotbar block (one type in this phase); hold X to keep mining; L/R
  cycle the hotbar later. Y also uses the equipped power-up (later phases).
- Works in local 2P and online 2P.
**Accept:** same seed → same first screen (screenshot compare); `ow_gen` unit test passes on macOS; a scripted 2-
instance online run of 3,600 frames with digging has no hash mismatch; iOS/Android still build.

### Phase 2 — Big world, saves, inventory
Window re-basing (players can walk the whole width), chunk store + edit journal, world save/load, a hotbar
inventory with block items.
- The hotbar is 8 small slots at the bottom of the screen, replacing the top item box. L/R cycle the slots, and L+R
  opens the inventory screen (QUESTIONS G1b). The HUD is drawn by the port, not by SMW's status bar code.
- Per-player view cameras for online play (2.3): a spike first, then the build.
**Accept:** walk 3 windows right and back, edits persist; quit/reload restores edits; online rollback test with edits
across a re-base passes; save file round-trip test.

### Phase 2b — Headless server and drop-in join
`--server` headless mode, free player slots, join/leave mid-session.
**Accept:** server runs 1 h headless with no window; a client joins at minute 5, a second at minute 10, the first
leaves and rejoins; no hash mismatch; edits made by a client that left are still in the world.

### Phase 3 — Health, armor, power-ups as equipment
HP/armor HUD, damage intercept, respawn at spawn point, power-ups as equipped items; Y uses the equipped item
(cape spin, fireball, future item powers).
**Accept:** a Goomba-class hit removes set HP, not the power-up; 0 HP respawns; equipment survives save/load and
rollback; hash test.

### Phase 3b — Deep world and generation v2 (owner, 2026-12-19)
Spike S5 (vertical positions), vertical re-base, chunked edit store outside the snapshot, noise library, block
registry, open-world tileset with original block art, `OwGenChunk` layers 1-5 (surface, biome map with 3 starter
biomes — grassland, forest, cave — material mix, caves, ores).
**Accept:** walk/dig from the surface to the bottom and across 3 biomes with the self-check clean; same seed → same
chunks on two machines (hash test over 1,000 chunks); a cave and an ore vein appear for >= 3 test seeds; online run
across vertical and horizontal re-bases with no divergence; 60 fps on iPhone.

### Phase 4 — Enemies with HP and deterministic spawning
Spawn table per biome (start with grassland), enemy HP, damage values.
**Accept:** same seed + same inputs → same spawns on two instances; a 3-HP enemy needs 3 stomps; online hash test.

### Phase 5 — Crafting and resources
Ores by depth, a crafting station block, recipes (data file), crafting power-up items.
Item registry (blocks, ores, bars, tools, power-ups); recipes in a data file (inputs -> output, station needed);
a crafting bench block and a furnace (ore -> bar); a crafting screen in the L+R menu; tools with dig speed tiers
(harder blocks need a better pick); crafted blocks (bricks, planks, glass) and crafted power-ups.
Ores by depth come from Phase 3b; this phase gives them a use.
**Accept:** recipe table unit test; craft a power-up from mined ore in a scripted run.

### Phase 5b — Tools and weapons (owner, 2026-12-21)
Shovel, axe, sword, thrown hammer, boomerang and bombs act on the world and on enemies. Fireballs and the cape act on
the world too. See [TOOLS.md](TOOLS.md), tickets 120-124.
**Accept:** each tool in a scripted run; self-check clean; online with no divergence.

### Phase 6 — Town building
Design: [RELATIONSHIPS.md](RELATIONSHIPS.md) (founded towns, blueprints) and [FARMING.md](FARMING.md).

Houses (valid-room check), a town zone around spawn, prosperity value.
**Accept:** room validity unit test; prosperity changes saved and synced.

### Phase 7 — NPCs
**Superseded (2026-12-21) by [VILLAGES.md](VILLAGES.md):** generated villages and cavern outposts, NPC traders and dialogue, coin blocks, houses, settling, night raids and day/night visuals. Tickets 108-116.

Townsfolk move in on conditions, shop/trade UI, relationship value.
**Accept:** NPC arrives when conditions are met (scripted); buy/sell round trip; relationship persists.

### Phase 8 — The creep
**Dropped (owner, 2026-12-22):** night raids replace it. Kept below for the record.

Enemy stronghold region, creep spreading on a deterministic tick, pushback mechanics.
**Accept:** creep advance is identical on two instances; converted tiles save and load.

### Phase 9 — Biomes
Terrain art and rendering: [TILESET_PIPELINE.md](TILESET_PIPELINE.md), tickets 066-078 (render path spike, packs in
the game, refresh, blending, placed blocks, walls, liquids, decorations).
Rules from the SMW reference study: [BIOMES.md](BIOMES.md) (surface regions of 300-900 columns, underground pocket
biomes in Worley cells, a set-dressing pass with anchors, and the one-tileset-in-VRAM constraint, spike 057).
One ticket set per biome: grassland, forest, ghost house, cave, castle, sky, desert/cheese, ice, Star Road — tiles,
generation rules, enemy table.
**Accept per biome:** appears for ≥ 3 test seeds; its enemies spawn only there.

### Phase 10 — Mining depth
Depth layers, ore tiers, deeper = harder enemies, lighting if feasible.
**Accept:** ore distribution test per depth; performance holds 60 fps on iPhone.

### Phase 11 — Story: the seven keys (owner, 2026-12-21)
Design: [STORY.md](STORY.md). Seven strongholds in the sub-biomes, each with a puzzle route and a boss that drops a
key (difficulty 1 → 7); optional ghost houses and side strongholds with puzzles; Bowser's castle opens with all 7 keys.
Stronghold and castle walls are unbreakable. Depends on Phases 4-5 (enemy HP, items), generator v2 in the game (072)
and the terrain art path (Phase 9). Tickets 079-090.
**Accept:** a scripted run on a fixed seed beats stronghold 1 and gets its key; online play stays in sync through a
boss fight; walls of a stronghold can't be mined.

Ports (owner, 2026-12-22): PC only for now, macOS and Windows, with controller and mouse + keyboard. Mobile and touch
are not a priority. Controls and the standalone app: [CONTROLS.md](CONTROLS.md).
