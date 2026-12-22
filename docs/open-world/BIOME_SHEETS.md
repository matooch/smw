# Biome sheets

Written 2026-12-22 by the design lead. One sheet per place: feel, shape, contents, look and sound. Materials are in
[BALANCE.md](BALANCE.md) §1; enemy HP, damage, coins and drops are in §2. Shapes follow [BIOMES.md](BIOMES.md), which
ticket 144 is building.

**[Code]** is a fact from `ow/int-1222` (9c11a5c). **Everything else is a proposal.** Tiles are 16 px; rows are world rows.

## Decisions
- **Desert and snow: keep them inside the plains family, but make each a real place.** Today sand and snow come in
  300-column stripes that cross every family except the Kingdom [Code], so a forest can have a sand stripe. Instead, each
  whole **plains region** picks one of three looks, 1 in 3 each: meadow, desert, snowfield. Each has its own enemies,
  plants, background and music. No new family and no new save data.
- **Star Road: drop it as a biome and use its idea for travel.** Ancient **star wells** link the world: find one, and you can
  jump to any other you have found. The name and art are new. They solve the travel problem in a world 2 million columns
  wide, and they give the night garden a purpose.
- **Pockets stay as they are:** six kinds, in cells of 80 x 60 tiles, about 1 cell in 6 [Code].

## 1. Rules for every biome

### Sprite sets
SMW loads four sprite graphics files for a level. The first two are always the same; a **set** picks the other two. An
enemy from another set draws as garbage. So each biome's enemies come from **one set**.
- **Today's tables break this.** The cave table mixes Dry Bones (castle set 1), Swooper and Buzzy Beetle (underground set 3)
  and Monty Mole (forest set 0). Desert and snow mix sets 0 and 3. Ticket 141 should expect wrong graphics there.
- **The groups come from the private graphics atlas,** not from a play test. View each sprite before relying on it.
- **At a border,** two sets can be on screen. Best fix: draw each enemy from its own set in the extended renderer.
  Simple fix: change sets only when no enemy from the old one is alive.

### Enemy tables
| Biome | Set | Enemies (weight) | Average HP / damage / coins |
|---|---|---|---|
| Plains | 0 | Goomba 6, Green Koopa 3, Rex 1 | 1.6 / 2.5 / 1.5 |
| Desert | 5 | Bob-omb 3, Pokey 3, Yellow Koopa 3, Dino Torch 1 | 3.8 / 4.5 / 3.2 |
| Snow | 3 | Sliding Koopa 4, Blue Koopa 3, Buzzy Beetle 3 | 3.3 / 3.6 / 2.3 |
| Forest | 0 | Goomba 4, Red Koopa 3, Monty Mole 2, Wiggler 1 | 2.9 / 3.0 / 2.1 |
| Sky heights | 0 | Green Para-Koopa 5, Super Koopa 3, Para-Goomba 2, Lakitu 1 | 3.0 / 3.2 / 3.0 |
| Night garden | 2 | Para-Goomba 4, Yellow Koopa 3, Volcano Lotus 2, Rex 1 | 2.9 / 2.9 / 2.5 |
| Kingdom | 0 | Goomba 7, Green Koopa 3 | 1.3 / 2.3 / 1.3 |
| Upper caverns | 3 | Buzzy Beetle 5, Swooper 4, Spike Top 2, Chargin' Chuck 1 | 4.3 / 4.4 / 3.5 |
| Deep caverns | 3 | Spike Top 4, Swooper 3, Mega Mole 2, Chargin' Chuck 2 | 6.6 / 5.3 / 4.6 |
| Lava layer | 1 | Dry Bones 5, Bony Beetle 4, Magikoopa 1 | 6.6 / 7.1 / 5.3 |
| Root hollow | 0 | Monty Mole 4, Goomba 3, Wiggler 2, Jumping Piranha 2 | 3.9 / 3.6 / 2.8 |
| Mushroom grotto | 2 | Para-Goomba 4, Volcano Lotus 3, Goomba 3, Sumo Bro 1 | 3.0 / 2.9 / 2.7 |
| Flooded maze | 4 | Cheep Cheep 5, Blurp 4, Porcu-Puffer 1 | 3.1 / 4.7 / 2.8 |
| Ghost cellar | 7 | Boo 5, Eerie 4, Fishin' Boo 1, Big Boo 1 | 5.5 / 5.4 / 4.5 |
| Castle ruins | 1 | Dry Bones 5, Bony Beetle 3, Magikoopa 1 | 6.6 / 7.1 / 5.3 |
| Lava cave | 3 | Dino Torch 5, Spike Top 3, Buzzy Beetle 2 | 4.8 / 5.3 / 4.3 |

- **Weights** work as in `OwSpawnPick`. Alive at once: 4 by day, 6 at night and underground [Code].
- **Pockets use their own table,** not the layer's. Day and night use the same table; night has twice the rate [Code].
- **Hazards** (Thwomp, Podoboo, Blargg, Urchin) are placed by the generator, not spawned by weight.
- **HP must be hooked up** for every sprite here. Today only Goombas and green Koopas survive a stomp by HP [Code].

### Light, sound and backgrounds
- **Light** is given as a percentage of daylight before torches. Today depth alone dims to 60% from 40 rows down, and night
  multiplies on top, even underground [Code]. Proposal: use the sheet's value underground and ignore the time of day.
- **Torch radius** is 7 tiles (ticket 142), a lamp 10.
- **Music** names a mood and the closest theme in the player's own ROM. Nothing from the ROM is committed.
- **Backgrounds** are original art or drawn in code, with one strong shape per biome.

## 2. Surface families
Regions are 300-900 columns wide with 16-32 column blends [Code]. Measured share of columns over 3 seeds: plains 31%,
forest 18%, sky 16%, night 17%, Kingdom 18%.

### Meadow (plains, look 1)
| | |
|---|---|
| **Feel** | A bright first morning: open, safe, easy to read |
| **Shape** | Mostly flat. Plateaus 3-8 high and 6-24 wide, 1-3 per screen; hills up to 6 rows [Code] |
| **Blocks** | Grass, 3-6 rows of dirt, stone |
| **Plants** | Tufts, small plants, berry bushes; wild root and grain in patches of 3-5 |
| **Enemies** | Set 0: Goomba 6, Green Koopa 3, Rex 1 |
| **Unique resource** | Root and grain, the base of cooking |
| **Hazard** | None by day; twice the spawns at night |
| **Landmark** | Overgrown watchtower (§5) |
| **Light, background** | 100%. Layered round hills, slow clouds |
| **Music** | Cheerful walking tune (overworld theme) |

### Desert (plains, look 2)
| | |
|---|---|
| **Feel** | Hot, empty and full of buried things |
| **Shape** | Long dunes, 4-6 rows high over 30-40 columns. Few plateaus, no gaps |
| **Blocks** | Sand on top and through the soil band; stone below |
| **Plants** | Low thorn plants (give fiber), dry tufts. No berries |
| **Enemies** | Set 5: Bob-omb 3, Pokey 3, Yellow Koopa 3, Dino Torch 1 |
| **Unique resource** | Sand for glass; the most buried caches |
| **Hazard** | Bob-omb blasts, which also break the ground under you |
| **Landmark** | Sunken caravan (§5) |
| **Light, background** | 100%, warm tint. Flat-topped rocks, heat shimmer drawn in code |
| **Music** | Dry, sparse, plucked (athletic theme, or silence with wind) |

### Snowfield (plains, look 3)
| | |
|---|---|
| **Feel** | Quiet and clean, with ice worth mining underneath |
| **Shape** | Flat shelves with steps of 2-3 rows; frozen ponds 6-12 wide |
| **Blocks** | Snow on top, dirt, stone with ice patches at every depth under it [Code] |
| **Plants** | Bare shrubs (fiber), white-capped bushes |
| **Enemies** | Set 3: Sliding Koopa 4, Blue Koopa 3, Buzzy Beetle 3 |
| **Unique resource** | Snow, ice, ice seeds |
| **Hazard** | Slippery ice, if the engine's own slippery floor works in this window; otherwise none |
| **Landmark** | Frozen giant (§5) |
| **Light, background** | 100%, cool tint. Pale peaks; light snowfall, picture only |
| **Music** | Soft bells (overworld theme, slower) |

### Forest
| | |
|---|---|
| **Feel** | Closed in and busy, with something always overhead |
| **Shape** | Flat ledges with gaps of 2-4 tiles. Canopy 3-5 thick, 8-12 rows up. Trunks every 5-12 columns |
| **Blocks** | Grass, dirt; trunks give wood; leaves break at a touch |
| **Plants** | Ferns, berry bushes, hanging vines that work as rope |
| **Enemies** | Set 0: Goomba 4, Red Koopa 3, Monty Mole 2, Wiggler 1 |
| **Unique resource** | Wood and tree seeds |
| **Hazard** | Wigglers that chase when hit; Monty Moles from the ground |
| **Landmark** | Hollow elder tree (§5) |
| **Light, background** | 85% under the canopy. Rows of trunks fading into green |
| **Music** | Warm, low woodwinds (forest level theme) |

- The canopy needs gaps at least 4 wide, so a player can build up out of it.

### Sky heights
| | |
|---|---|
| **Feel** | Wide open air, where one missed jump costs you the climb |
| **Shape** | Mushroom caps 3-7 wide on thin stalks, 2-6 apart, heights varying by 4. A checkered mesa every 2-3 screens |
| **Blocks** | Cap tops, log bridges, cloud patches 3-6 wide |
| **Plants** | Trailing vines under the caps; air blossoms (fiber) |
| **Enemies** | Set 0: Green Para-Koopa 5, Super Koopa 3, Para-Goomba 2, Lakitu 1 |
| **Unique resource** | Cloud, which can be placed in open air; wings |
| **Hazard** | Falling. It is a long way down, not death: ground stays below, with ways back up |
| **Landmark** | Kite mast (§5) |
| **Light, background** | 100%. Cloud sea with far mushroom tops |
| **Music** | Light and quick (athletic theme) |

- **Change from BIOMES.md:** it says there is no ground below. Keep ground 20-30 rows down, with a climbable vine every 40
  columns. Digging and the underground need it, and falls don't hurt.
- Lakitu follows the player, so allow at most 1 alive, and none within 60 columns of a village.

### Night garden
| | |
|---|---|
| **Feel** | Always dusk: beautiful, and a little wrong |
| **Shape** | Mesas at 2-3 heights, flower stalks 6-12 tall, vine bridges between them |
| **Blocks** | Dark grass with dotted caps, dirt, stone |
| **Plants** | Giant pale flowers, glowcaps in the shade, spore puffs |
| **Enemies** | Set 2: Para-Goomba 4, Yellow Koopa 3, Volcano Lotus 2, Rex 1 |
| **Unique resource** | Surface glowcaps; starfall craters with nova ore |
| **Hazard** | Volcano Lotus pollen falling from mesa edges |
| **Landmark** | Star well: always at least 1 per region |
| **Light, background** | 60% at all hours; plants glow. Hedge outlines, large moon, falling stars |
| **Music** | Slow and dreamy (star world theme) |

- Dim light only. The night spawn rate still follows the clock.

### Kingdom
| | |
|---|---|
| **Feel** | Home: chimney smoke, voices, and something to protect |
| **Shape** | Gentle hills of up to 4 rows [Code]. Mushroom trees about every 8 columns. Villages 40-80 wide |
| **Blocks** | Grass, dirt, stone; village planks, roofs, back walls |
| **Plants** | Mushroom trees, bushes, village flower beds, grain fields |
| **Enemies** | Set 0: Goomba 7, Green Koopa 3. None in villages by day [Code] |
| **Unique resource** | Stalks and caps; traders, beds, smiths |
| **Hazard** | Night raids: 1 night in 5 while a player is near [Code] |
| **Landmark** | The village itself; the bell post that rings for raids |
| **Light, background** | 100%. Patchwork fields, far windmills |
| **Music** | Friendly small-town tune; drums join in a raid (original, or the overworld theme) |

- **Raiders by keys:** 0-1 Goombas and green Koopas; 2-3 add red Koopas and Rexes; 4-5 add Spinies and Bob-ombs; 6-7 add
  Chucks. All are in set 0. From 2 keys the captain is a Chargin' Chuck with 10 + 3 + 3 x keys HP.

## 3. Depth layers
Bounds are [Code]: surface band to 30 rows down, upper caverns to row 279, deep caverns to 447, lava layer 448-507, then
bedrock.

| | Surface band | Upper caverns | Deep caverns | Lava layer |
|---|---|---|---|---|
| **Feel** | The cellar of the biome above | A first real cave: curious, not cruel | Big, dark, far from home | The floor of the world is on fire |
| **Shape** | Solid; no caves in the first 20 rows except entrance shafts [Code] | Winding tunnels 1-2 wide, small caverns [Code] | Large caverns, wide floors, long drops | Low halls over flat lava seas; stone islands 4-10 wide |
| **Blocks** | Dirt or sand, stone, gravel, clay | Stone, gravel, clay | Stone, clay, mud below row 300 | Dark stone, mud, hanging rock |
| **Plants** | Roots showing through | Moss, small glowcaps (1 per 60 columns) | Glowcaps, pale vines | Charred stumps |
| **Enemies** | The surface family's | Set 3: Buzzy Beetle 5, Swooper 4, Spike Top 2, Chuck 1 | Set 3: Spike Top 4, Swooper 3, Mega Mole 2, Chuck 2 | Set 1: Dry Bones 5, Bony Beetle 4, Magikoopa 1 |
| **Unique resource** | Coal | Copper, iron | Silver, gold, gems | **Nova ore**, the most gems |
| **Hazard** | None | Drops into the dark | Mega Moles; getting lost | Lava, Podoboos leaping from it |
| **Landmark** | Entrance shaft, 1-2 per 1,024 columns [Code] | Miner's camp (§5) | Cavern outpost [Code]; gem geode (§5) | Bowser's castle; cold forges (§5) |
| **Light** | 80% | 50% | 30% | 55%, orange, from the lava |
| **Background** | Packed earth | Rock wall with hanging stone | Far pillars, faint crystals | Red glow, black columns |
| **Music** | The biome's | Echoing drips (underground theme) | The same, lower and slower | Heavy drums (castle theme) |

- **Lava seas** fill connected space to a flat row. No island gap is wider than 5 tiles, so a running jump crosses it.
- **Bowser's castle** needs about 200 columns of this layer kept clear.

## 4. Cave pockets
Each fills a cell of up to 80 x 60 tiles. The generator must leave **60 x 30 tiles** free of required features in each, for a
stronghold. "Cells per 1,000" is pocket area divided by cell area, over 3 seeds.

| Pocket | Depth [Code] | Cells per 1,000 columns | Stronghold |
|---|---|---|---|
| Root hollow | Upper only | 1.6 | 1 |
| Mushroom grotto | Any | 2.0 | 2 |
| Flooded maze | Any | 1.6 | 3 |
| Ghost cellar | Any | 2.6 | 5 |
| Castle ruins | Deep only | 0.6 | 6 |
| Lava cave | Deep only | 1.6 | 7 |

- **Story strongholds don't use these odds.** STRONGHOLDS §3.1 picks the place first and makes the right pocket around it.
  This table is for all the others, which hold loot, landmarks and ordinary exploring.
- **Castle ruins are rare,** about one per 1,600 columns. Raise them to the lava cave's rate by taking from ghost cellars.
- **Stronghold enemies** should also come from their pocket's sprite set.

### Root hollow
| | |
|---|---|
| **Feel** | Under the forest's feet: soft, tangled, alive |
| **Shape** | The forest upside down: a leafy, bumpy floor; roots 1-2 wide from ceiling to floor every 5-12 columns; thin dirt ledges |
| **Blocks** | Dirt, root wood (gives wood), packed leaves |
| **Plants** | Hanging root hairs (fiber), pale ferns, berries under gaps in the roof |
| **Enemies** | Set 0: Monty Mole 4, Goomba 3, Wiggler 2, Jumping Piranha 2 |
| **Unique resource** | Wood underground; tree seeds, 1 per 20 root tiles |
| **Hazard** | Monty Moles from walls; leaf floors that drop you one ledge |
| **Landmark** | Heart root: a trunk 4 wide through the whole pocket, with a cache at its base |
| **Light, background** | 60%, green. Woven roots |
| **Music** | Muffled forest tune (forest theme, quiet) |

### Mushroom grotto
| | |
|---|---|
| **Feel** | A secret garden that glows and bounces |
| **Shape** | One large cavern. Caps 3-7 wide on stalks at many heights, 2-6 apart; open floor below |
| **Blocks** | Stalk, cap, mud floor, stone shell |
| **Plants** | Glowcaps everywhere, spore puffs, red bounce caps that throw you 5 tiles up, 8 with jump held |
| **Enemies** | Set 2: Para-Goomba 4, Volcano Lotus 3, Goomba 3, Sumo Bro 1 |
| **Unique resource** | Spores; mud above row 300 |
| **Hazard** | Volcano Lotus pollen; Sumo Bro's fire on the floor |
| **Landmark** | Grandmother cap: one cap 15 wide with a cache on top |
| **Light, background** | 75%, teal and pink. Giant soft mushroom shapes |
| **Music** | Round, bubbly, slow (underground theme until there is an original one) |

### Flooded maze
| | |
|---|---|
| **Feel** | Beautiful blue corridors, and not enough air |
| **Shape** | Corridors 2-4 wide, walls as thick as the passages, pillars. All water, with an air bell about every 25 tiles of route |
| **Blocks** | Stone, clay, crystal veins (dressing; they glow and don't drop) |
| **Plants** | Kelp (fiber), shells that open when hit |
| **Enemies** | Set 4: Cheep Cheep 5, Blurp 4, Porcu-Puffer 1 (only at a water surface) |
| **Unique resource** | Scales; pearls, 2-3 shells per pocket |
| **Hazard** | Breath, 20 seconds; Urchins in dead ends |
| **Landmark** | Drowned bell: a sunken village bell that makes a big air pocket |
| **Light, background** | 55%, blue. Shafts of light, crystal outlines |
| **Music** | Floating waltz (underwater theme) |

- Air bells must be closer than 20 seconds of swimming. If swimming can't work in this window (ticket 144), build it as a
  dry crystal maze with set 3 enemies, and keep stronghold 3's water inside its own rooms.

### Ghost cellar
| | |
|---|---|
| **Feel** | Someone lived down here, and still does |
| **Shape** | Tiers of wooden walkways on posts, 5-7 rows apart; brick columns every 8-16; doorways, some leading nowhere |
| **Blocks** | Planks, brick, back wall, broken furniture |
| **Plants** | None. Cobwebs (fiber) |
| **Enemies** | Set 7: Boo 5, Eerie 4, Fishin' Boo 1, Big Boo 1 |
| **Unique resource** | Wisps; planks and brick to salvage |
| **Hazard** | Deep darkness; Boos advance when you look away, and torches hold them 4 tiles back |
| **Landmark** | Set table: a lit dining room with fresh stew on the table, 1 per pocket |
| **Light, background** | 20%, the darkest place. Windows with moonlight that can't be real |
| **Music** | Creaks and a slow organ (ghost house theme) |

### Castle ruins
| | |
|---|---|
| **Feel** | An older king's fortress; the traps still work |
| **Shape** | Stone rooms 12-20 wide with stepped outlines, arches, fallen floors; lava pits 3-5 wide |
| **Blocks** | Stone brick, brick, iron bars set in walls (dressing) |
| **Plants** | Dead ivy (fiber) |
| **Enemies** | Set 1: Dry Bones 5, Bony Beetle 3, Magikoopa 1 |
| **Unique resource** | Bone; chests with silver and gold bars |
| **Hazard** | Thwomps, 1 per room at most, always with a safe spot; lava pits |
| **Landmark** | Broken throne: a hall with a cracked statue. Its plaque names the seven strongholds |
| **Light, background** | 40%, with torches already burning. Arches, chains, tall windows on rock |
| **Music** | Slow march (castle theme) |

- These walls are normal stone brick and can be mined. Only the stronghold itself is castle stone.

### Lava cave
| | |
|---|---|
| **Feel** | Heat and speed: stop moving and you cook |
| **Shape** | Wide cave, floor and ceiling both uneven; lava fills every basin below one flat row; stepping stones 2-4 wide |
| **Blocks** | Dark stone, gravel, ember vents |
| **Plants** | Fire blossoms, 1-2 per pocket, dropping a fire seed |
| **Enemies** | Set 3: Dino Torch 5, Spike Top 3, Buzzy Beetle 2 |
| **Unique resource** | Embers, 3-5 vents per pocket; fire seeds |
| **Hazard** | Lava; Blargg, 1 per basin at least 8 wide, which shows its eyes for a second first |
| **Landmark** | Glass falls: a frozen curtain of glass where lava met water |
| **Light, background** | 65%, red. Smoke and slow sparks |
| **Music** | Low, fast pulse (castle theme, quick) |

- Snow and ice cool lava into stone, so a player who visits the snowfield first can build a safe road.

## 5. Landmarks and small discoveries
Placed from the seed, like villages. Each has one clear shape, visible from a screen away. Loot is given once.

| # | Landmark | Where | How often | What it is and what you get |
|---|---|---|---|---|
| 1 | **Star well** | Night garden; rarely elsewhere | 1 per night region, 1 in 4 other regions | A ring of old stones around a pool of light. Press place on it to wake it, then jump to any well you have woken. Free, but not during a raid or a boss |
| 2 | **Starfall crater** | Night garden | 1 per 4,000 columns | A smoking hole with 6 nova ore. Needs a gold pick: a promise you see early and return for |
| 3 | **Overgrown watchtower** | Meadow | 1 per 1,500 | Climb 12 rows. A spyglass shows the direction of the nearest unfound stronghold; a chest holds seeds |
| 4 | **Sunken caravan** | Desert | 1 per 800 | A wagon roof poking out of the sand. Dig down for 3 chests; one has a tool of your tier |
| 5 | **Frozen giant** | Snowfield | 1 per 1,500 | A huge shape in ice, never explained. Melt or dig to its hand: an ice seed and a pearl |
| 6 | **Hollow elder tree** | Forest | 1 per 1,500 | Go inside and climb. A spotted egg in a nest at the top, 1 time in 3; else tree seeds and berries |
| 7 | **Kite mast** | Sky heights | 1 per 1,200 | A pole with a torn kite on the highest cap: 8 cloud, 4 wings, and a view |
| 8 | **Miner's camp** | Upper caverns | 1 per 600 | A cold fire, a rope and a diary page. Torches, iron ore, and a pointer to the nearest pocket biome |
| 9 | **Gem geode** | Deep caverns | 1 per 1,000 | A hollow ball 7 wide, lined with 5 gems. The shell is hardness 60: a silver pick opens it, a gold pick takes the gems |
| 10 | **Cold forge** | Lava layer | 1 per 1,500 | An ancient anvil and furnace on an island, usable on the spot, with 2 nova bars |

- **Story hooks:** the watchtower, the broken throne and the miner's diary point the way to strongholds.
  SCRIPT.md owns the words.
- **Every region has at least one** landmark or village, so walking 600 columns always finds something.

## 6. What to build first
1. One sprite set per biome (§1). Without it most of these tables draw garbage.
2. Whole-region desert and snow, with ticket 144, because both change existing worlds.
3. Pocket shapes and lava, then the pocket enemy tables, light and plants.
4. Star wells, watchtowers and miner's camps. The other landmarks can follow in any order.
