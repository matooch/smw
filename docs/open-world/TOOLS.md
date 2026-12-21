# Tools and weapons

The owner's request (2026-12-21): tools and weapons that act on the world the way the cape and the fire flower do. For
example a shovel, a pickaxe and a sword.

## What exists
- **Picks.** Copper to gold picks (036/037) speed up mining with Y and are needed for ores. They have no swing and no
  other use.
- **Power-ups.** Equipped power-ups (029): Y throws fire or spins the cape, using SMW's own physics. They hit enemies,
  but they don't change the world: blocks, snow, plants.
- **Enemies.** Enemies have HP (053), with a damage hook for stomps and fireballs.
- **Buttons.** Y breaks or uses, and X places (QUESTIONS G-answer, 037).

## Design (defaults, marked ⓓ: the owner can change any)

### One rule
The selected hotbar item decides what Y does. A tool table, an extra part of the item registry, gives each tool:
- its kind: dig, melee, throw or place-and-fuse;
- its reach, swing time, damage, knockback and tier;
- the materials it's fast on.

Everything runs in the simulation: integer-only, saved, hashed and deterministic online.

### The tools ⓓ
| Tool | Y does | Acts on the world |
|---|---|---|
| **Pickaxe** (exists) | Mines; a short swing is shown | Fast on stone and ores; the tier gates ores |
| **Shovel** | Digs | Fast on soft blocks: dirt, grass, sand, gravel, clay, mud, snow. Slow on stone |
| **Axe** | Chops | Fast on mushroom stems and caps, wood and furniture; drops wood, for planks |
| **Sword** | A melee arc in front of Mario | Damages enemies through the HP hook, with knockback. Cuts plants and vines. Tiers copper-gold |
| **Hammer** | Thrown in an arc, like a Hammer Bro | Damages enemies and breaks weak blocks (glass, dirt, plants). Limited ammo ⓓ, or a cooldown |
| **Boomerang** | Thrown, flies out and back | Damages enemies on the way out and back; picks up dropped items it touches |
| **Bomb** | Placed with X, lit with Y; a short fuse | Breaks blocks in a radius (not protected, village or bedrock blocks) and hurts enemies and players |

### Power-ups acting on the world (the owner's example)
- **Fire flower:** a fireball melts ice and snow, and lights torches. ⓓ It doesn't burn grass, to avoid fire spread.
- **Cape:** a spin breaks plants and grass tufts. ⓓ It doesn't break real blocks, so it stays a combat move.

### Art and legal
- **Committed art.** Swing arcs and held-tool pictures are original, drawn in code or as original PNGs, like the
  hotbar icons and the NPCs (111).
- **Thrown hammer and boomerang.** These may reuse SMW's own in-game sprite graphics at runtime, because the game
  draws from the owner's ROM. Nothing ROM-derived is committed.

### Crafting
- **Recipes.** Tools are added to the recipe table (038). Shovel and axe: bars plus wood. Sword: 2 bars. Hammer:
  iron bars. Boomerang: silver. Bomb: coal or gunpowder ⓓ (a new ore drop) plus iron.
- **Traders.** Traders (113) sell some of them.

## Open questions (QUESTIONS.md T1-T3; defaults above)
- **T1.** Should a sword hurt other players online (PvP)? Default: no.
- **T2.** Hammers: limited ammo or a cooldown? Default: a cooldown (2 s).
- **T3.** Can bombs break blocks players placed in villages? Default: only in your own claimed house (114).

## Build order
| # | Ticket | Depends on | Owner |
|---|---|---|---|
| 120 | Tool framework: the tool table, a Y swing with original art and a hit box; shovel and axe as dig kinds | 037, 053 | Codex |
| 121 | Sword: melee damage, knockback, tiers, recipes | 120 | Codex |
| 122 | Thrown tools: hammer and boomerang | 120 | Codex |
| 123 | Bombs: place, fuse, radius break, damage | 120 | Codex |
| 124 | Power-ups on the world: fireballs melt ice and snow and light torches; the cape cuts plants | 029 | Qwen |
