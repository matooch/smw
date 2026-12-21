# Story mode: the seven keys (owner, 2026-12-21)

Bowser is taking over the world. Seven of his minions hold strongholds in the sub-biomes. Each boss guards a **key**.
With all seven keys the player can open **Bowser's castle**, fight through it and defeat Bowser.

This document is the design. The tickets are in [tickets/README.md](tickets/README.md) (Phase 11). Decisions (defaults accepted 2026-12-21) are in
[QUESTIONS.md](QUESTIONS.md) (ST1-ST6).

## 1. The arc

1. **Explore.** The open world plays as it does now: mining, building, crafting and enemies. The story runs alongside
   it and never locks the sandbox.
2. **Find the seven strongholds**, one per sub-biome. They come in a soft order, easy to hard: the nearest and
   shallowest is number 1, the deepest is number 7.
3. **Beat each stronghold:** a puzzle route through the building, then the boss. The boss drops a key.
4. **Ghost houses and side strongholds** are optional sub-bosses with harder puzzles. They give rewards (power-ups,
   rare materials, map hints), not keys.
5. **Bowser's castle** opens once a player holds all 7 keys. It is a long castle run with puzzle rooms, then the
   final fight.
6. **Afterwards:** the world stays playable. Strongholds can be revisited for rewards, but their keys don't drop again.

## 2. The seven strongholds (proposal)

The order follows depth and danger in the generator's biome map (055). The boss characters are SMW's own sprites,
whose code already exists in this port, where they work outside their original rooms. Otherwise they are hybrid
bosses built from ordinary enemies (§4).

| # | Biome (generator) | Stronghold | Puzzle theme | Boss idea | Difficulty |
|---|---|---|---|---|---|
| 1 | Forest-root hollow (`RootHollow`) | Root fort | Hit switches to open doors in order | Giant Goomba (hybrid: HP, splits into small Goombas) | 1 · teaches stomp-HP and keys |
| 2 | Mushroom grotto (`MushroomGrotto`) | Spore keep | Bounce caps; reach ledges by timing | Koopa captain (hybrid: shell dashes, calls 2 Koopas) | 2 |
| 3 | Flooded crystal maze (`FloodedMaze`) | Sunken fort | Raise and lower the water with valves to open paths | Underwater boss (Rip Van Fish/Blurp swarm with a leader) | 3 |
| 4 | Sky heights (`Sky`, surface) | Cloud tower | Platforms that appear and vanish; cloud riding | Cloud guy (Lakitu hybrid: throws Spinies, has HP, keeps his cloud) | 4 |
| 5 | Ghost cellar (`GhostCellar`) | Haunted manor | Fake doors, Boo rings, lights that reveal the real route | Big Boo with HP (hits only when it isn't facing you) | 5 |
| 6 | Castle ruins (`CastleRuins`) | Ruined fortress | Push blocks, crushers, a timed key run | Reznor pair (stock sprite, rotating platforms, collapsing bridge) | 6 |
| 7 | Lava cave (`LavaCave`) | Magma citadel | Rising lava; route planning under a timer | A Koopaling-style final minion (see ST2) | 7 · very hard |
| ★ | Lava layer (`LavaLayer`, bottom of the world) | **Bowser's castle** | Every earlier puzzle theme, combined | Bowser | final |

**Difficulty scale.** Each number up adds one of the following:
- more boss HP;
- faster attack patterns;
- more puzzle steps;
- fewer checkpoints;
- tighter timers.

Number 1 should be beatable by a new player with a stone pick. Number 7 should need good gear (gold tier, a cape or
fire power-up) and real puzzle skill.

## 3. Strongholds as structures

- **Placed by the generator.** Each stronghold is a hand-made prefab that the generator places deterministically from
  the seed. There is one per biome instance chosen for the story, with the nearest valid one per number. It is placed
  the same way as set dressing (056), but as a whole building.
- **Protected walls.** Stronghold and castle walls are a new material, **castle stone**, that can't be broken
  (hardness 0, like bedrock). Inner puzzle blocks follow the puzzle's own rules. Normal blocks a player places inside
  a stronghold are allowed, but placing is blocked in boss arenas and on puzzle cells, so the puzzles can't be
  skipped by building around them.
- **Puzzle parts.** These are a small fixed set, reused and combined:
  - switches and switch blocks, which can use SMW's ON/OFF and P-switch behaviour where it fits;
  - doors and locked doors;
  - push blocks and timed platforms;
  - water level and lava level;
  - Boo-light reveals.
- **Deterministic state.** All puzzle and boss state lives in `g_ow`, is saved field by field, and is hashed. Online
  play stays in sync.

## 4. Bosses

- **Stock bosses first.** Big Boo, Reznor and Bowser have stock sprite code in this port. The Koopaling fights depend
  on Mode 7 rooms (`UploadMode7KoopaBossesAndLavaAnimation`), so they probably can't run inside the open-world
  window. A spike (079) decides which stock fights can run in the world, and which need a separate **arena room**
  that is loaded on entry, the way SMW enters a boss door.
- **Hybrid bosses** are ordinary enemies made into bosses: a bigger sprite, HP from the spawn/HP table (040/053),
  scripted attack phases and summoned minions. Examples are the Goomba, Koopa, Lakitu cloud guy and Boo leader. They
  need no Mode 7.
- **Drops.** Each boss drops its key as an inventory item: items 64-70 for keys 1-7, which can't be dropped or
  crafted. Sub-bosses drop rewards.

## 5. Multiplayer

The keys are per world, not per player (proposal, ST3). A boss beaten by anyone counts for everyone in that world. The
castle opens when the world holds all 7 keys. A boss arena locks behind the players who entered it, and players who
arrive later wait outside or spectate (ST4).

## 6. Art and terrain

New art goes through [TILESET_PIPELINE.md](TILESET_PIPELINE.md) as graphics requests:
- castle-stone walls (unbreakable, one look per stronghold theme);
- puzzle blocks;
- doors;
- key items, as 8 icons;
- a key-door frame for Bowser's castle.

Boss and enemy sprites reuse SMW's sprites from the player's own ROM at run time. Nothing ROM-derived is committed.
