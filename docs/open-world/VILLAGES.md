# Villages, NPCs, raids and day/night

The owner's request (2026-12-21), paraphrased:
- Pockets of civilization on the surface and in caverns, where non-violent NPCs roam, trade and talk.
- Coin blocks to hit.
- Villages in the "Mushroom Kingdom" that you can settle in and live in.
- Houses to explore.
- Enemy raids at some nights.
- An integrated day/night cycle.

This replaces the earlier PLAN Phase 7 ("townsfolk move in"), where you build the town. Here, **villages exist in the
world** from generation, and you can **join** one.

## What exists to build on
- **Clock.** The day/night clock (049) runs and is saved, hashed and shown as a sun or moon icon. Spawns are denser
  at night and underground (050). There is **no visual darkening yet**.
- **World data.** The generator (052-056) knows biomes and has a set-dressing pass (`OwDecorate`), so it can place
  structures.
- **Enemies.** Enemies have HP (053), and there are spawn rules (040/050).
- **Shared state.** Inventories and items exist (036-042). Ticket 107 makes the world near-infinite. Ticket 106 makes
  players independent, so a village is shared state that any player can visit.

## Design (defaults, marked ⓓ: the owner can change any)

### 1. Pockets of civilization
- **Surface villages** generate in the Mushroom Kingdom biome. ⓓ This is a new grassland sub-biome: gentle hills
  with mushroom trees. There is about 1 village per 600-1,000 columns of that biome, each 40-80 columns wide.
- **Cavern outposts** are smaller: 1-3 huts and a lantern, in large caves below row 200, rarer than villages. They
  give miners a place to trade and rest.
- **Generation.** Both are part of generation: a structure pass after `OwDecorate`, fully determined by the seed and
  position. With 107, they repeat endlessly across the world.
- **Flat ground.** Village ground is flattened where it is built. ⓓ It is protected from spawns: no enemy spawns by
  day within the village bounds.

### 2. NPCs
- **Who they are.** Non-violent townsfolk. They wander within their village, go inside at night, and come out at
  dawn.
- **Art and legal.** ⓓ They use original designs and names, per QUESTIONS L1, because the repo is public. They are
  drawn with the custom-sprite path that the co-op Toad and Toadette use (`coop_characters.dat`). See CHARACTERS.md.
- **Roles** ⓓ:
  - **Trader:** buys and sells items for coins.
  - **Smith:** upgrades picks and armor with ores.
  - **Guide:** gives hints and points toward the minion bosses (STORY.md).
  - **Innkeeper:** a bed. Sleeping skips the night and sets your respawn.
  - Cavern outposts have one trader each.
- **Dialogue.** Walk up and press Up to talk. A text box shows lines from a small table that depends on the role,
  the time of day, the story progress and your relationship with the village.
- **Determinism.** NPC movement runs in the simulation: deterministic and saved. Only NPCs near a player's window are
  simulated in full. Distant villages keep only a coarse state (who is home, any raid damage), which is updated on a
  fixed tick.

### 3. Coins and coin blocks
- **Coins become the currency** for trading. The HUD shows a coin count, which is saved.
- **Coin blocks** are hittable ?-blocks, reusing SMW's question block behavior. Some are placed by generation in
  villages, caverns and ruins. ⓓ They refill slowly, once per in-game day, so they aren't farmable.
- **Other sources.** Coins also come from enemies, minion bosses and selling to traders.

### 4. Houses
- **Same world, no loading screen.** Houses are walk-in structures in the world itself. A door is an open frame you
  walk through, and the interior has a back wall and furniture: beds, chests, shelves, a crafting bench.
- **Village blocks** are protected ⓓ: you can't mine them unless you live there.
- **Chests** hold loot on generation. Each chest's loot is generated once and saved when opened.
- **Multi-room houses** use ladders or stairs. SMW climbing vines and nets can serve as ladders.

### 5. Settling: "live there"
- **Claiming.** Talk to the innkeeper or a village elder to claim an empty house ⓓ (one per player). Your respawn
  point moves there.
- **Building.** You can mine and build freely inside your claimed house and its plot.
- **Joining.** The village counts you as a resident: better prices, more dialogue, and NPCs defend with you during
  raids.
- **Multiplayer.** Several players can settle in one village. Online, claims are shared world state.

### 6. Night raids
- **When.** ⓓ On about 1 night in 5 (by the seed and the day number, so it's deterministic), a village near a player
  is raided.
- **Who.** Raiders are a themed group from the biome's enemy set, for example Koopas and Goombas led by a
  Hammer Bro-type captain.
- **Warning and play.** Raiders arrive from both sides at dusk, with a warning: a bell and a HUD banner. NPCs flee
  indoors.
- **Outcome.** ⓓ Raiders damage only placed blocks: doors and things you built. They never touch the village's
  generated walls.
  - If you defend, you get coins and a reputation boost.
  - If the village is lost, traders close for a day.
- **Absent players.** Raids happen only when a player is within range. An unwatched village isn't raided, which
  keeps the cost bounded and the outcome fair.

### 7. Day/night, integrated
- **Darkening.** The screen darkens through dusk, night and dawn by tinting the palette or using color math.
  Underground is always darker. Torches and lanterns light the area near them (later: the "light" ticket).
- **Render only.** The look comes from the clock, which is already deterministic state. The tint itself isn't saved
  or hashed.
- **Gameplay at night:** more spawns (done in 050), raids, NPCs indoors, and sleeping in a bed skips to dawn. Online,
  sleeping needs all players in a zone to sleep ⓓ.

## Open questions (QUESTIONS.md V1-V6; defaults above)
- **V1.** NPC look and names: original designs (recommended), or Toad-like via the owner's own sprite overlays only?
- **V2.** Can you mine village blocks? Default: only inside your claimed house.
- **V3.** Raids: how often (default 1 night in 5), and what can raiders destroy (default: placed blocks only)?
- **V4.** Currency: SMW coins as money (default), or a separate trade currency?
- **V5.** Sleeping online: all players in the zone must sleep (default), or a vote?
- **V6.** Mushroom Kingdom: a new surface biome (default), or villages in every grassland?

## Build order (tickets to write: 108-116)
| # | Ticket | Depends on |
|---|---|---|
| 108 | Day/night look: palette tint by clock, darker underground (render only) | 049 |
| 109 | Coins as currency: HUD count, save, coin blocks that refill per day | 036 |
| 110 | Mushroom Kingdom biome and village generation: structure pass, flattening, houses with back walls | 056, 107 |
| 111 | NPC actor: wander, go home at night, sprite overlay, coarse state for distant villages | 110, 106 |
| 112 | Dialogue: text box, line tables, talk with Up | 111 |
| 113 | Trading screen: buy and sell with coins (reuses the inventory UI) | 109, 111 |
| 114 | Settling: claim a house, respawn there, build rights, residents | 110 |
| 115 | Night raids: deterministic schedule, raider groups, warning, rewards | 111, 053 |
| 116 | Cavern outposts | 110, 111 |

108 and 109 are small and independent, so they're good Qwen tickets now.
