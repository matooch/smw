# Open-world mode: vision

Status: partly built; what is left is in [REMAINING.md](REMAINING.md). See [PLAN.md](PLAN.md) for how, [QUESTIONS.md](QUESTIONS.md)
for open decisions, and [WORKFLOW.md](WORKFLOW.md) for how the work is run.

Items marked **(suggestion)** were added by Claude while organizing; everything else is the owner's idea as given.

## One line

An open-world, Terraria-like sandbox mode built on this Super Mario World engine: its physics and graphics, plus
new graphics where needed, played alone or with the existing 2–4 player simultaneous co-op, local and online.

## Pillars

1. **The engine's feel.** SMW's player physics and graphics, with new graphics where the original has none.
2. **Play together.** Uses the multiplayer backend already built (simultaneous co-op, local and online) and the same
   multiplayer format: same player setup, lobby, Bonjour/Tailscale discovery, rollback netcode.
   An always-on headless server that people can join and leave freely (owner, 2026-12-18).
3. **A world you change.** Break blocks, place blocks, craft.
4. **A world that is yours.** Generated from a random seed.
5. **A reason to build.** A town that grows, threatened by a slowly advancing enemy power.

## The world

- Generated from a random seed.
- Mining underground.
- Biomes to explore, based on SMW's biomes, each with its own enemies:
  - grassland
  - forest
  - ghost house
  - cave
  - castle
  - sky
  - desert / cheese
  - ice (Vanilla Dome style)
  - Star Road
- **(suggestion)** Depth layers: surface → shallow caves → deep caves → a molten/castle layer at the bottom, so
  "mining depth" is a progression axis as well as a biome.
- **(suggestion)** The seed is shown on the world-create screen and in the pause menu so players can share worlds.

## A sprawling world (owner, 2026-12-19)

- A sprawling world with different caverns and biomes, generated from the seed.
- Different noise calculations generate mixed types of blocks and resources.
- Resources are used to craft items and other blocks.
- Think Terraria and Minecraft.

## Interacting with the world

- Break blocks and place blocks.
- Crafting.
- Controls (owner, 2026-12-18): SNES layout kept — B jump, A spin jump, Y run/grab. X digs and places. Y also uses
  the equipped tool or power-up (cape spin, throw fire, any other item power).
- Gather resources to find and create power-ups.
- **(suggestion)** Blocks drop themselves as items; an inventory (hotbar + bag) holds them; a crafting station is a
  placeable block, as in the genre.

- Play-test notes (owner, 2026-12-20):
  - **Placing.** Blocks are placed next to an adjacent block, not free in the air. Place with X is fine.
  - **Breaking.** A fresh press-and-hold of Y next to a block (not Y held for running) breaks it over time, like
    hitting in Minecraft.
  - **Tools.** Tools break certain blocks and make breaking faster.
  - **Aiming.** A floating selector shows which block you are about to hit, or where you will place (helps a lot on
    a controller). The mouse and keyboard layout needs refining: the mouse should aim at the block to hit or place.
  - **Tile looks.** Tiles should look like the original game's biomes: a surrounded ground tile shows full fill, and
    an exposed side shows the biome's grass top or side. Tiles update from what is next to them.

## Players

- Health and armor instead of one-hit deaths.
- Power-ups make you stronger and work like equipped items, not a temporary form (e.g. a fire power-up is gear you
  equip, not a form you lose on the first hit).
- **(suggestion)** Getting hit costs health, never the equipped power-up. Death drops some items/coins and
  respawns you in town.

## Enemies

- Enemies spawn.
- Each biome has its own enemies.
- Enemies have health and deal set damage ("hit points").
- **(suggestion)** Stomping and other SMW attacks deal damage instead of always killing, so stronger enemies take
  several hits.

## The town

- A Mushroom Kingdom-style town the players build up and prosper in.
- NPCs (red Toads) move into the town.
  - They sell things and trade.
  - Players can build relationships with them.
- **(suggestion)** An NPC moves in when a condition is met (a house of the right size exists, the town has a
  certain item or prosperity level), as in the genre.

## The threat

**Changed (owner, 2026-12-22):** night raids replace the creeping corruption below.

- Bowser's power grows in another part of the land and slowly creeps toward the town.
- **(suggestion)** The creep converts tiles into a corrupted "castle" biome over time; players push it back by
  defeating strongholds or placing cleansing blocks. Its speed is tunable and it pauses while no one is online.

## Legal guardrail (applies to everything above)

The original game's graphics, sound and levels are only ever read at run time from the player's own
`smw_assets.dat`, extracted from their own ROM. Anything new (tiles, NPCs, items, UI, music) is original work.
Decided (2026-12-18): all new characters, places and the mode itself get original designs and names; the Mario
names above describe the intent only. See PLAN.md › Risks and QUESTIONS.md › Legal.

## Story mode (owner, 2026-12-21)
Bowser is taking over: beat seven minion bosses in the sub-biomes for seven keys, then storm his castle. Design in
[STORY.md](STORY.md); Phase 11 in PLAN.

## Character customization (owner, 2026-12-21)
Accessories, colours and possibly original character reworks: [CHARACTERS.md](CHARACTERS.md).

## PC first, villagers and farming (owner, 2026-12-22)
- PC only for now, with controller and mouse + keyboard, as a standalone app: [CONTROLS.md](CONTROLS.md).
- Villagers with personalities, relationships, permanent death and jobs, and player-founded towns:
  [RELATIONSHIPS.md](RELATIONSHIPS.md).
- Farming, food and seeds: [FARMING.md](FARMING.md).
