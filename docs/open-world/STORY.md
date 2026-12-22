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
| 2 | Mushroom grotto (`MushroomGrotto`) | Spore keep | Bounce caps; reach ledges by timing | Iggy | 2 |
| 3 | Flooded crystal maze (`FloodedMaze`) | Sunken fort | Raise and lower the water with valves to open paths | Morton | 3 |
| 4 | Sky heights (`Sky`, surface) | Cloud tower | Platforms that appear and vanish; cloud riding | Lemmy | 4 |
| 5 | Ghost cellar (`GhostCellar`) | Haunted manor | Fake doors, Boo rings, lights that reveal the real route | Ludwig | 5 |
| 6 | Castle ruins (`CastleRuins`) | Ruined fortress | Push blocks, crushers, a timed key run | Roy | 6 |
| 7 | Lava cave (`LavaCave`) | Magma citadel | Rising lava; route planning under a timer | Wendy | 7 · very hard |
| ★ | Lava layer (`LavaLayer`, bottom of the world) | **Bowser's castle** | Every earlier puzzle theme, combined | Larry guards the gate, then Bowser | final |

**Boss line-up (owner, 2026-12-22).** The giant Goomba is first and the Koopalings move up behind it. There are seven
Koopalings and six strongholds left, so the seventh guards the gate, right before Bowser's castle. The order is a proposal
(the original game's). The bosses planned here before (Koopa captain, underwater swarm, cloud guy, Big Boo,
Reznor) become the mini-bosses of ghost houses and side strongholds.

**Cost:** every Koopaling needs an arena room (spike S12), so the arena system is now needed for stronghold 2.

**Difficulty scale.** Each number up adds one of the following:
- more boss HP;
- faster attack patterns;
- more puzzle steps;
- fewer checkpoints;
- tighter timers.

Number 1 should be beatable by a new player with a stone pick. Number 7 should need good gear (gold tier, a cape or
fire power-up) and real puzzle skill.

## 3. Strongholds as structures

**Updated 2026-12-22:** [STRONGHOLDS.md](STRONGHOLDS.md) replaces this section where they differ. The place is chosen first and
the right biome is made around it, and nothing can be placed inside except torches.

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

- **Stock bosses need arena rooms.** Spike [S12](spikes/S12-bosses.md) tested Big Boo, Reznor, Bowser and all seven
  Koopalings: none is playable in the open-world window. Each gets a separate **arena room** loaded on entry, the way
  SMW enters a boss door.
- **Hybrid bosses** are ordinary enemies made into bosses: a bigger sprite, HP from the spawn/HP table (040/053),
  scripted attack phases and summoned minions. Examples are the Goomba, Koopa, Lakitu cloud guy and Boo leader. They
  need no Mode 7.
- **Drops.** Each boss drops its key as an inventory item: items 64-70 for keys 1-7, which can't be dropped or
  crafted. Sub-bosses drop rewards.

## 4b. Death and difficulty (owner, 2026-12-22)

Death gets harsher as bosses fall. The numbers are proposals:

| Keys held | On death (Normal) |
|---|---|
| 0-1 | Respawn at your bed or home, lose 10% of your coins |
| 2-4 | Lose 25% of your coins and drop your bag where you died. You keep the hotbar and worn gear |
| 5-7 | Lose 50% of your coins and drop your bag and hotbar. You keep worn gear |

- **Dropped items wait** in a satchel for one in-game day. Dying again doesn't remove the first satchel.
- **In a boss arena,** the satchel appears outside the door.
- **Difficulty,** chosen when the world is made: **Easy** always uses the first row, **Normal** the table, **Hard** starts
  at the second row with stronger enemies. A one-life mode could come later.
- **Online,** the keys are shared, so the penalty is the same for everyone.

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
