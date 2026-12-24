# Balance: resources, recipes, combat, economy, progression

Written 2026-12-22 by the design lead. This file owns the game's numbers. BOSSES.md, STRONGHOLDS.md and SCRIPT.md refer
to it; enemy weights per biome are in [BIOME_SHEETS.md](BIOME_SHEETS.md).

- **[Code]** is a fact read from `ow/int-1222` (9c11a5c). **Everything else is a proposal.**
- 2 HP is one heart. 60 frames is one second. An in-game day is 10 real minutes: 6 of day, 4 of night [Code].
- All rules are integer math. Fractions like 3/4 mean multiply, then divide, rounding down.

## 1. Resources

### 1.1 Natural materials
Dig time is `hardness / (1 + pick tier)` frames, at least 2 [Code]. Rows are world rows: the surface is near 120, the
floor is 508. "Per 1,000" is a count of tiles per 1,000 columns, from running the generator over 3 seeds and 19,200
columns.

| Id | Material | Where | Per 1,000 | Pick needed | Used for |
|---|---|---|---|---|---|
| 1 | Grass | Surface, not desert or snow | 643 | none | Building; tilled for crops |
| 2 | Dirt | 3-6 rows under the surface | 3,860 | none | Bench; building; tilled for crops |
| 3 | Stone | Everywhere below that | 280,000 | none | Stations, stone brick, building |
| 4 | Sand | Desert | 763 | none | Glass |
| 5 | Gravel | Patches in stone | 19,700 | none | **Slingshot ammo; stone brick** |
| 6 | Clay | Patches in stone | 18,400 | none | Brick; cook pot |
| 7 | Mud | Patches below row 300 | 10,300 | none | **Compost; the only soil for spores** |
| 8 | Snow | Snowfield | 204 | none | **Ice; snow cone; cools lava** |
| 9 | Ice | Patches in stone under snowfields | 9,600 | none | **Frost bomb, frost charm, ice flower; cools lava** |
| 10 | Copper ore | Rows 130-250 | 2,381 | none | Tier 1 |
| 11 | Iron ore | Rows 180-350 | 1,966 | copper | Tier 2, anvil, bombs |
| 12 | Silver ore | Rows 250-450 | 1,352 | iron | Tier 3, cape, charms |
| 13 | Gold ore | Rows 330-500 | 802 | silver | Tier 4, fire flower |
| 14 | Gem | Rows 420-500 | 81 | gold | Power-ups, trade |
| 19 | Coal | Rows 100-150 | 183 | none | Torches, bombs, nova bars |
| 31 | **Nova ore** (new) | Rows 450-507 | about 200 (target) | gold | Tier 5 |

The where, count and pick columns are [Code], except nova ore. The use column is the proposal.

- **Nova ore** is the one tier above gold: a dark ore with a slow violet glow. Hardness 90, tool tier 4. It takes over the
  copper share of the ore cells below row 450, where copper can't generate, with a gate near 8,600 instead of 49,152.
  The ore loop stops at the first match, so it must check depth before choosing the kind.
- **Coal:** extend it to row 250 at 1 in 160. Today it stops at row 150, but torches are needed below that.
- **Cooling lava:** placing snow or ice on a lava tile uses the block up and leaves stone.

### 1.2 Wood
- **Wood (23)** drops from forest trunks and root hollow roots, one per tile. Hardness 16, fast with an axe. 1 wood makes
  4 planks.
- **Stalk (59) and cap (60)** come from Kingdom mushroom trees, which average 4 stalks and 1 cap, about one tree every 8
  columns (measured). 1 stalk makes 2 planks. Every world starts beside a Kingdom village [Code], so a new player always
  has them.
- **They grow back.** A tree seed grows a forest tree in 3 days. A cap planted on grass grows a mushroom tree in 3 days.

### 1.3 Gathered and dropped materials
| Id | Material | From | Used for |
|---|---|---|---|
| 90 | Fiber | Cut tufts and plants, 2 each; Pokeys and Piranhas | Rope, bed, armor, compost, banner |
| 91 | Shell | Koopas, beetles, Spinies | Shell broth, trade |
| 92 | Wing | Winged enemies, Swoopers | Cape, swift shoes |
| 93 | Bone | Dry Bones, Bony Beetles | Miner charm, trade |
| 94 | Wisp | Boos and Eeries | Frost charm, trade |
| 95 | Ember | Dino Torches, ember vents in the lava cave | Fire flower |
| 96 | Scale | Fish | Reed mask |
| 97 | Pearl | Flooded maze shells, Porcu-Puffers | Miner charm, best trade good, best gift |
| 98 | Cloud | Sky heights, Lakitus | Swift shoes. Also a block that can be placed in open air |
| 110-113 | Berries, root, grain, glowcap | Wild plants, then farms | Food, lantern |
| 122-125 | Tree seed, spore, fire seed, ice seed | See section 5.4 | Planting |

## 2. Enemies
**[Code] today:** every enemy contact costs 4 HP; the table's damage is not used. Only the Goomba and green Koopa keep
their HP against stomps and fireballs. Other enemies lose HP only to tools. Enemies give points, no coins and no drops.

Rules:
- **One row per sprite, everywhere.** `OwEnemyBySprite` returns the first match, so per-biome HP for the same sprite can't
  work: a cave Buzzy Beetle gets the desert's 3 HP. Deeper places use tougher sprites instead.
- **Stomp damage is 1** (as today), 2 with heavy boots.
- **Drops and coins go straight to the player who lands the kill.** No dropped-item object exists. Roll with
  `OwHash3(seed, spawn count, slot)`.
- **Can't be stomped:** Spiny, Spike Top, Pokey, Dino Torch, Volcano Lotus and all ghosts. Ghosts are hurt by tools only.
- **Hazards, not enemies:** Thwomp 10 damage, Thwimp 6, Blargg 8, Podoboo 6, Urchin 6. No HP, coins or drops.
- **Sprite set** is the stock sprite graphics set the enemy needs ("any" is always loaded). See BIOME_SHEETS §1.

| Id | Enemy | HP (old) | Damage (old) | Coins | Drop | Sprite set | Hits: copper / iron / silver / gold / nova |
|---|---|---|---|---|---|---|---|
| 0F | Goomba | 1 (1) | 2 (2) | 1 | cap, 1 in 6 | any | 1 / 1 / 1 / 1 / 1 |
| 04 | Green Koopa | 2 (2) | 3 (3) | 2 | shell, 1 in 3 | any | 1 / 1 / 1 / 1 / 1 |
| 05 | Red Koopa | 3 (3) | 3 (4) | 2 | shell, 1 in 3 | any | 2 / 1 / 1 / 1 / 1 |
| 06 | Blue Koopa | 3 (new) | 4 (new) | 2 | shell, 1 in 3 | any | 2 / 1 / 1 / 1 / 1 |
| 07 | Yellow Koopa | 3 (new) | 3 (new) | 2 | shell, 1 in 3 | any | 2 / 1 / 1 / 1 / 1 |
| 09 | Green Para-Koopa | 3 (new) | 3 (new) | 3 | wing, 1 in 3 | any | 2 / 1 / 1 / 1 / 1 |
| 10 | Para-Goomba | 2 (new) | 2 (new) | 2 | wing, 1 in 4 | any | 1 / 1 / 1 / 1 / 1 |
| AB | Rex | 4 (4) | 4 (6) | 3 | root, 1 in 4 | SP3 13 | 2 / 2 / 1 / 1 / 1 |
| 71 | Super Koopa | 3 (new) | 4 (new) | 3 | wing, 1 in 2 | SP3 13 | 2 / 1 / 1 / 1 / 1 |
| BD | Sliding Koopa | 3 (new) | 3 (new) | 2 | shell, 1 in 4 | SP3 13 | 2 / 1 / 1 / 1 / 1 |
| 0D | Bob-omb | 2 (1) | 6 (7) | 3 | bomb, 1 in 3 | any | 1 / 1 / 1 / 1 / 1 |
| 91 | Chargin' Chuck | 10 (6) | 7 (8) | 7 | 2 silver ore, 1 in 2 | any | 5 / 4 / 3 / 2 / 2 |
| 4D | Monty Mole | 4 (3) | 4 (5) | 3 | coal, 1 in 3 | 0 | 2 / 2 / 1 / 1 / 1 |
| 86 | Wiggler | 8 (new) | 5 (new) | 5 | tree seed, 1 in 2 | 0 | 4 / 3 / 2 / 2 / 1 |
| 13 | Spiny | 3 (3) | 4 (5) | 3 | shell, 1 in 4 | 0 | 2 / 1 / 1 / 1 / 1 |
| 4F | Jumping Piranha | 4 (new) | 4 (new) | 3 | 2 fiber, 1 in 2 | 0 | 2 / 2 / 1 / 1 / 1 |
| 1E | Lakitu | 5 (new) | 4 (new) | 5 | 3 cloud, always | 0 | 3 / 2 / 2 / 1 / 1 |
| 70 | Pokey | 6 (new) | 4 (new) | 4 | 2 fiber, 1 in 2 | 5 | 3 / 2 / 2 / 1 / 1 |
| 6F | Dino Torch | 5 (new) | 6 (new) | 5 | ember, 1 in 3 | SP3 13 | 3 / 2 / 2 / 1 / 1 |
| 11 | Buzzy Beetle | 4 (3) | 4 (3) | 3 | shell, 1 in 2 | 3 | 2 / 2 / 1 / 1 / 1 |
| BE | Swooper | 3 (3) | 4 (5) | 3 | wing, 1 in 3 | 3 | 2 / 1 / 1 / 1 / 1 |
| 2E | Spike Top | 5 (new) | 5 (new) | 4 | shell, 1 in 2 | 3 | 3 / 2 / 2 / 1 / 1 |
| BF | Mega Mole | 12 (new) | 6 (new) | 6 | 2 iron ore, 1 in 2 | 3 | 6 / 4 / 3 / 2 / 2 |
| 99 | Volcano Lotus | 4 (new) | 4 (new) | 4 | glowcap, 1 in 2 | 2 | 2 / 2 / 1 / 1 / 1 |
| 9A | Sumo Bro | 10 (new) | 6 (new) | 7 | iron bar, 1 in 3 | 2 | 5 / 4 / 3 / 2 / 2 |
| 15 | Cheep Cheep | 2 (new) | 4 (new) | 2 | scale, 1 in 3 | 4 | 1 / 1 / 1 / 1 / 1 |
| C2 | Blurp | 3 (new) | 5 (new) | 3 | scale, 1 in 3 | 4 | 2 / 1 / 1 / 1 / 1 |
| C3 | Porcu-Puffer | 9 (new) | 7 (new) | 6 | pearl, 1 in 4 | 4 | 5 / 3 / 3 / 2 / 2 |
| 37 | Boo | 5 (new) | 5 (new) | 4 | wisp, 1 in 3 | 7 | 3 / 2 / 2 / 1 / 1 |
| 38 | Eerie | 3 (new) | 5 (new) | 3 | wisp, 1 in 5 | 7 | 2 / 1 / 1 / 1 / 1 |
| AE | Fishin' Boo | 8 (new) | 6 (new) | 7 | 2 wisp, 1 in 2 | 7 | 4 / 3 / 2 / 2 / 1 |
| 28 | Big Boo | 16 (new) | 8 (new) | 10 | 3 wisp, always | 7 | 8 / 6 / 4 / 3 / 2 |
| 30 | Dry Bones | 6 (5) | 7 (6) | 5 | bone, 1 in 2 | 1 | 3 / 2 / 2 / 1 / 1 |
| 31 | Bony Beetle | 7 (new) | 7 (new) | 5 | bone, 1 in 2 | 1 | 4 / 3 / 2 / 2 / 1 |
| 1F | Magikoopa | 8 (new) | 8 (new) | 8 | gem, 1 in 8 | 1 | 4 / 3 / 2 / 2 / 1 |

## 3. Recipes
At most 3 inputs per recipe [Code]. "Existing" and "changed" compare with `kOwRecipes`; "changed (station)" keeps the inputs.
Swords, shovels and axes above copper cost more than today and use up the previous tier, like picks. Today they take 2
bars at a bench while the smith asks 3 bars plus coins for the same step, so the smith is a trap.

**Stations:** bench 1 and furnace 2 [Code]; new **anvil 3, cook pot 4, charm table 5**. A station counts within 6 tiles.
Today stations do nothing: every recipe works anywhere, and a bench or furnace can't be placed [Code]. Copper gear is
made at a bench, iron and above at an anvil. **All recipes are visible from the start**; missing inputs are greyed out.
Boss gear is never crafted.

**Stations**

| Output (id) | Count | Station | Inputs | Status |
|---|---|---|---|---|
| BENCH (24) | 1 | hand | 8 STONE + 4 DIRT | existing |
| FURNACE (25) | 1 | bench | 20 STONE | existing |
| ANVIL (104) | 1 | bench | 4 IRON BAR + 10 STONE | new |
| COOK POT (105) | 1 | bench | 3 COPPER BAR + 4 CLAY | new |
| CHARM TABLE (106) | 1 | anvil | 3 SILVER BAR + 4 GLASS + 6 PLANK | new |

**Materials**

| Output (id) | Count | Station | Inputs | Status |
|---|---|---|---|---|
| TORCH (20) | 4 | hand | 1 COAL + 1 STALK | new (142) |
| PLANK (52) | 4 | hand | 1 WOOD | new |
| PLANK (52) | 2 | hand | 1 STALK | new |
| COPPER BAR (32) | 1 | furnace | 3 COPPER ORE | existing |
| IRON BAR (33) | 1 | furnace | 3 IRON ORE | existing |
| SILVER BAR (34) | 1 | furnace | 3 SILVER ORE | existing |
| GOLD BAR (35) | 1 | furnace | 3 GOLD ORE | existing |
| NOVA BAR (71) | 1 | furnace | 3 NOVA ORE + 1 COAL | new |
| BRICK (26) | 2 | furnace | 2 CLAY | existing |
| GLASS (27) | 1 | furnace | 2 SAND | existing |
| STONE BRICK (99) | 4 | bench | 4 STONE + 2 GRAVEL | new |
| ICE (9) | 1 | hand | 4 SNOW | new |
| ROPE (103) | 4 | hand | 3 FIBER | new |
| COMPOST (121) | 4 | hand | 2 MUD + 2 FIBER | new |

**Building and furniture**

| Output (id) | Count | Station | Inputs | Status |
|---|---|---|---|---|
| ROOF (53) | 4 | bench | 1 CAP + 2 PLANK | new |
| WOOD, STONE, BRICK, S.BRICK, SAND WALL, WINDOW (54, 144-148) | 2 | hand | 1 PLANK, STONE, BRICK, STONE BRICK, SAND or GLASS | built, 190 |
| FENCE (100) | 2 | bench | 1 PLANK + 1 STALK | new |
| DOOR (55) | 1 | bench | 6 PLANK | new |
| BED (56) | 1 | bench | 4 PLANK + 6 FIBER + 1 CAP | new |
| CHEST (57) | 1 | bench | 8 PLANK + 1 COPPER BAR | new |
| LAMP (101) | 1 | bench | 1 GLASS + 1 TORCH | new |
| SIGN (102) | 1 | bench | 2 PLANK + 1 STALK | new |
| TROUGH (108) | 1 | bench | 6 PLANK + 1 COPPER BAR | new |
| NEST (109) | 1 | bench | 4 PLANK + 6 FIBER | new |
| TOWN BANNER (107) | 1 | bench | 10 PLANK + 12 FIBER + 5 IRON BAR | new |

**Tools and weapons**

| Output (id) | Count | Station | Inputs | Status |
|---|---|---|---|---|
| WOOD PICK (142) | 1 | hand | 3 PLANK | new, 2026-12-22 |
| PIPE (143), 2 | 1 | anvil | 6 IRON BAR + 4 COPPER BAR | new, 2026-12-23 |
| COPPER PICK (48) | 1 | bench | 6 COPPER BAR | existing |
| COP. SHOVEL (40) | 1 | bench | 2 COPPER BAR + 1 STONE | existing |
| COPPER AXE (44) | 1 | bench | 2 COPPER BAR + 1 STONE | existing |
| COPPER SWORD (36) | 1 | bench | 2 COPPER BAR | existing |
| IRON PICK (49) | 1 | anvil | 6 IRON BAR + 1 COPPER PICK | changed (station) |
| IRON SHOVEL (41) | 1 | anvil | 4 IRON BAR + 1 COP. SHOVEL + 2 PLANK | changed |
| IRON AXE (45) | 1 | anvil | 4 IRON BAR + 1 COPPER AXE + 2 PLANK | changed |
| IRON SWORD (37) | 1 | anvil | 4 IRON BAR + 1 COPPER SWORD | changed |
| SILVER PICK (50) | 1 | anvil | 6 SILVER BAR + 1 IRON PICK | changed (station) |
| SIL. SHOVEL (42) | 1 | anvil | 4 SILVER BAR + 1 IRON SHOVEL + 2 PLANK | changed |
| SILVER AXE (46) | 1 | anvil | 4 SILVER BAR + 1 IRON AXE + 2 PLANK | changed |
| SILVER SWORD (38) | 1 | anvil | 4 SILVER BAR + 1 IRON SWORD | changed |
| GOLD PICK (51) | 1 | anvil | 6 GOLD BAR + 1 SILVER PICK | changed (station) |
| GOLD SHOVEL (43) | 1 | anvil | 4 GOLD BAR + 1 SIL. SHOVEL + 2 PLANK | changed |
| GOLD AXE (47) | 1 | anvil | 4 GOLD BAR + 1 SILVER AXE + 2 PLANK | changed |
| GOLD SWORD (39) | 1 | anvil | 4 GOLD BAR + 1 SILVER SWORD | changed |
| NOVA PICK (75) | 1 | anvil | 6 NOVA BAR + 1 GOLD PICK | new |
| NOVA SHOVEL (73) | 1 | anvil | 4 NOVA BAR + 1 GOLD SHOVEL + 2 PLANK | new |
| NOVA AXE (74) | 1 | anvil | 4 NOVA BAR + 1 GOLD AXE + 2 PLANK | new |
| NOVA SWORD (72) | 1 | anvil | 4 NOVA BAR + 1 GOLD SWORD | new |
| SLINGSHOT (88) | 1 | hand | 3 STALK + 2 FIBER | new |
| HOE (86) | 1 | bench | 1 COPPER BAR + 1 STALK | new |
| WATER CAN (87) | 1 | bench | 2 COPPER BAR | new |
| HAMMER (28) | 1 | anvil | 2 IRON BAR | changed (station) |
| BOOMERANG (29) | 1 | anvil | 2 SILVER BAR | changed (station) |
| BOMB (30) | 3 | bench | 1 COAL + 1 IRON BAR | existing |
| FROST BOMB (89) | 2 | bench | 1 BOMB + 3 ICE | new |

**Armor**

| Output (id) | Count | Station | Inputs | Status |
|---|---|---|---|---|
| COPPER HELM (76) | 1 | bench | 4 COPPER BAR + 2 FIBER | new |
| COPPER VEST (81) | 1 | bench | 6 COPPER BAR + 4 FIBER | new |
| IRON HELM (77) | 1 | anvil | 4 IRON BAR + 2 FIBER + 1 COPPER HELM | new |
| IRON VEST (82) | 1 | anvil | 6 IRON BAR + 4 FIBER + 1 COPPER VEST | new |
| SILVER HELM (78) | 1 | anvil | 4 SILVER BAR + 2 FIBER + 1 IRON HELM | new |
| SILVER VEST (83) | 1 | anvil | 6 SILVER BAR + 4 FIBER + 1 IRON VEST | new |
| GOLD HELM (79) | 1 | anvil | 4 GOLD BAR + 2 FIBER + 1 SILVER HELM | new |
| GOLD VEST (84) | 1 | anvil | 6 GOLD BAR + 4 FIBER + 1 SILVER VEST | new |
| NOVA HELM (80) | 1 | anvil | 4 NOVA BAR + 2 FIBER + 1 GOLD HELM | new |
| NOVA VEST (85) | 1 | anvil | 6 NOVA BAR + 4 FIBER + 1 GOLD VEST | new |

**Power-ups and accessories**

| Output (id) | Count | Station | Inputs | Status |
|---|---|---|---|---|
| MUSHROOM (16) | 1 | bench | 4 CAP + 1 BERRIES | changed |
| CAPE (17) | 1 | charm table | 4 SILVER BAR + 1 GEM + 4 WING | changed |
| FLOWER (18) | 1 | charm table | 3 GOLD BAR + 1 GEM + 2 EMBER | changed |
| ICE FLOWER (126) | 1 | charm table | 3 SILVER BAR + 1 GEM + 8 ICE | new |
| REED MASK (130) | 1 | bench | 2 GLASS + 4 SCALE + 3 FIBER | new |
| LANTERN (128) | 1 | anvil | 2 GLASS + 1 IRON BAR + 2 GLOWCAP | new |
| SWIFT SHOES (127) | 1 | charm table | 2 SILVER BAR + 2 WING + 4 CLOUD | new |
| MINER CHARM (129) | 1 | charm table | 4 SILVER BAR + 1 PEARL + 2 BONE | new |
| FROST CHARM (131) | 1 | charm table | 3 SILVER BAR + 12 ICE + 3 WISP | new |

**Food**

| Output (id) | Count | Station | Inputs | Status |
|---|---|---|---|---|
| BREAD (114) | 2 | cook pot | 3 GRAIN | new |
| STEW (115) | 1 | cook pot | 1 ROOT + 1 CAP | new |
| BERRY PIE (116) | 1 | cook pot | 2 GRAIN + 4 BERRIES | new |
| MINER SOUP (117) | 1 | cook pot | 2 ROOT + 1 GLOWCAP | new |
| SHELL BROTH (118) | 1 | cook pot | 2 ROOT + 2 SHELL | new |
| SNOW CONE (119) | 1 | hand | 2 BERRIES + 2 SNOW | new |
| HATCH FEED (120) | 1 | cook pot | 2 BERRIES + 1 GRAIN | new |

**Left out on purpose:** oven fuel, buckets, ladders (rope does it), fishing rod, bow (the slingshot does it), loom, and
dyes. Add one only when something needs it.

### 3.1 What the new items do
| Item | Effect |
|---|---|
| Slingshot | 1 damage, flies straight for 10 tiles, uses 1 gravel, 30-frame cooldown |
| Frost bomb | Freezes enemies for 3 seconds in the bomb's radius; turns water to ice and lava to stone. Breaks nothing |
| Rope | Climbable, passable, hangs from any solid block, up to 16 long |
| Pipe | 2 x 2 blocks on solid ground; down on top travels to the only other pipe, or opens a list; up to 64 a world; trader 150/50 |
| Stone brick | Raiders need 135 ticks to break it, against 45 for other blocks [Code: 45] |
| Lamp, lantern | Lamp: light radius 10, and a valid-house light. Lantern: light radius 5 while worn |
| Fence | Walking enemies turn around; players jump over. Keeps Yoshis in and enemies off crops |
| Trough, nest | A home keeps up to 6 Yoshis: 2, plus 2 per trough. An egg in a nest hatches in 2 days |
| Compost | One crop tile is one day further along. Once per planting |
| Mushroom (worn) | Big body, and **+1 armor**. Today it only makes the player a larger target |
| Swift shoes | Full run speed in half the time |
| Miner charm | Dig time x 3/4 |
| Reed mask | Breath lasts 40 seconds instead of 20 |
| Frost charm | Lava and fire damage halved |

**Slots:** hotbar 8, bag 24, and 1 power-up slot [Code]. Add **helm, vest and 2 accessory slots**.

## 4. Combat

### 4.1 Player
| Rule | Value |
|---|---|
| HP | 20, never grows [Code]. Armor is the growth |
| Damage taken | damage minus armor, at least 1 [Code] |
| Safe time after a hit | 127 frames [Code] |
| Healing today | Only by dying [Code]. **Add:** sleeping fills HP; food |
| Eating | Takes 40 frames; then 300 frames before eating again |
| Breath | 20 seconds, then 2 HP per second. Ignores armor |
| Lava | 2 HP every 30 frames, 5 seconds from full to dead. Ignores armor. 1 HP with a frost charm |
| Fall damage, hunger | None |

| Food | Heals | Extra |
|---|---|---|
| Berries / bread | 2 / 4 | |
| Root (raw) | 4 | |
| Stew | 8 | |
| Berry pie | 10 | The best plain heal |
| Miner soup | 6 | Dig time x 3/4 for 120 seconds. Doesn't add to the miner charm |
| Shell broth | 6 | +1 armor for 120 seconds |
| Snow cone | 4 | Lava damage halved for 60 seconds. Doesn't add to the frost charm |

### 4.2 Armor
| Tier | Helm | Vest | Set | Damage 4 / 7 / 10 becomes |
|---|---|---|---|---|
| None | 0 | 0 | 0 | 4 / 7 / 10 |
| Copper | 1 | 1 | 2 | 2 / 5 / 8 |
| Iron | 1 | 2 | 3 | 1 / 4 / 7 |
| Silver | 2 | 2 | 4 | 1 / 3 / 6 |
| Gold | 2 | 3 | 5 | 1 / 2 / 5 |
| Nova | 3 | 4 | 7 | 1 / 1 / 3 |

No set bonuses. Armor shows on the character (ticket 173); the numbers don't depend on it.

### 4.3 Weapons
| Weapon | Damage (today) | Notes |
|---|---|---|
| Stomp | 1 (1); 2 with heavy boots | Doubled on bosses |
| Copper, iron, silver, gold, nova sword | 2, 3, 4, 6, 8 (1, 2, 3, 4, none) | 18-frame swing, reach 32 px [Code]. Copper used to equal a free stomp |
| Slingshot | 1 | Needs gravel |
| Hammer | 5 (2) | 120-frame cooldown [Code] |
| Boomerang | 2 each way (1 each way) | Hits once out, once back [Code] |
| Bomb | 10 (3) | 180-frame fuse, radius 2 tiles [Code]. Costs the thrower 4 HP (today 2) |
| Fireball | 2 (1) | |
| Ice ball | 1 | Freezes for 60 frames. Bosses are slowed, not frozen |
| Cape spin | 3 | Today it cuts plants; enemy damage in this mode is not checked |

### 4.4 Bosses
**How a boss number is made:** HP = weapon damage x target hits. An opening allows 2 hits. Time = openings x cycle length +
time lost to phase changes. Example: 24 HP / 2 damage = 12 hits = 6 openings x 8 s + 12 s = 60 s.

| # | Boss | Expected weapon | Target hits | **HP, 1 player** | Cycle + extra | Fight |
|---|---|---|---|---|---|---|
| 1 | Giant Goomba | Copper sword 2, or stomp | 12 | **24** | 8 s + 12 s | 60 s |
| 2 | Iggy | Iron sword 3 | 16 | **48** | 9 s + 12 s | 84 s |
| 3 | Morton | Iron sword 3 | 18 | **54** | 9 s + 14 s | 95 s |
| 4 | Lemmy | Silver sword 4 | 20 | **80** | 9 s + 15 s | 105 s |
| 5 | Ludwig | Silver sword 4 | 22 | **88** | 10 s + 15 s | 125 s |
| 6 | Roy | Gold sword 6 | 24 | **144** | 10 s + 15 s | 135 s |
| 7 | Wendy | Gold sword 6 | 26 | **156** | 10 s + 20 s | 150 s |
| Gate | Larry | Nova sword 8 | 26 | **208** | 9 s + 15 s | 132 s |
| End | Bowser | Nova sword 8 | 40 | **320** | 10 s + 40 s | 240 s |

**No HP bar for three fights** (BOSSES.md decides, 2026-12-22): Iggy and Larry are pushed off the edge, 2 and 3 times. Bowser
takes 6 thrown Mechakoopas, 9 with 3-4 players. Their HP above and below is unused; their damage and fight lengths stand.
Big Boo takes 3 thrown blocks and Reznor 4 hits.

**More players:** HP x (100 + 60 x (players - 1)) / 100, set by who is in the arena when the door locks. It doesn't drop
when someone dies. Damage and speed don't change.

| Boss | 2 players | 3 | 4 | Time with 4 |
|---|---|---|---|---|
| Giant Goomba | 38 | 52 | 67 | 52 s |
| Iggy | 76 | 105 | 134 | 66 s |
| Morton | 86 | 118 | 151 | 77 s |
| Lemmy | 128 | 176 | 224 | 78 s |
| Ludwig | 140 | 193 | 246 | 95 s |
| Roy | 230 | 316 | 403 | 105 s |
| Wendy | 249 | 343 | 436 | 120 s |
| Larry | 332 | 457 | 582 | 105 s |
| Bowser | 512 | 704 | 896 | 180 s |

**Boss damage** against the armor a player should have by then:

| # | Expected armor | Touch / heavy attack | After armor | Hits to die: touch / heavy | With no armor |
|---|---|---|---|---|---|
| 1 | Copper 2 | 5 / 6 | 3 / 4 | 7 / 5 | 4 / 4 |
| 2 | Iron 3 | 6 / 8 | 3 / 5 | 7 / 4 | 4 / 3 |
| 3 | Iron 3 | 7 / 9 | 4 / 6 | 5 / 4 | 3 / 3 |
| 4 | Silver 4 | 8 / 10 | 4 / 6 | 5 / 4 | 3 / 2 |
| 5 | Silver 4 | 8 / 11 | 4 / 7 | 5 / 3 | 3 / 2 |
| 6 | Gold 5 | 9 / 12 | 4 / 7 | 5 / 3 | 3 / 2 |
| 7 | Gold 5 | 10 / 13 | 5 / 8 | 4 / 3 | 2 / 2 |
| Gate | Nova 7 | 12 / 14 | 5 / 7 | 4 / 3 | 2 / 2 |
| End | Nova 7 | 12 / 16 | 5 / 9 | 4 / 3 | 2 / 2 |

Boss rules:
- **One hit per player every 20 frames.** Bombs count once per 90 frames for the whole party; 16 can be lit at once [Code],
  which would be 160 damage in one frame.
- **Stomps deal double.** A stomp-only player does 2 a hit, the same as a copper sword. With heavy boots it is 4, the
  same as a silver sword, so SMW's own attack stays useful.
- **Minions** drop berries 1 time in 2 in a fight, and no coins.
- **Mini-bosses** (ghost houses, side strongholds): half the HP of the main boss of the same tier, same damage.

### 4.5 Difficulty
| | Easy | Normal | Hard |
|---|---|---|---|
| Enemy and boss HP | as listed | as listed | x 3/2, rounded up |
| Enemy and boss damage | -1, at least 1 | as listed | +2 |
| Death (STORY §4b) | First row always | The table | Starts at the second row |

## 5. Economy

### 5.1 What is wrong today
- **Stone sells for 2 coins** [Code]. By hand that is 3 blocks a second, about 360 coins a minute; a gold pick costs 120.
  Mining ore, farming and raids can't matter next to it.
- **Traders sell gold picks, capes and fire flowers from the first village** [Code].

### 5.2 Rules
1. **Traders don't buy common ground or wood** (sell price 0).
2. **Each trader has a purse for each player:** `100 + 40 x keys` coins per day, refilled at dawn. A sale larger than what
   is left is refused. This caps income without a price system, and gives a reason to visit other villages.
3. **Traders stock gear by keys:** copper at 0-1, iron at 2-3, silver at 4-5, gold at 6-7, never nova. Capes and flowers
   appear at 4 keys.
4. **Best relationship price is 15% off** (RELATIONSHIPS §2). No recipe makes a profit from bought inputs even then; this
   was checked for all of them.
5. **Smith:** 3 bars and 20 x tier coins, as today [Code]. This now always saves bars: 3 of 6 on a pick, 1 of 4 on other
   tools. Nova costs 100. The smith doesn't make armor.
6. **Coin blocks** pay 5 coins (today 1) and still refill daily.
7. **Raid won:** each defender gets 30 + 15 x keys, plus 10 for each resident player (today 20 plus 10).
8. **Village fine** after an attack: one day's purse. After a killing: five.

### 5.3 Prices
| Group | Buy price (sell = half, rounded down, unless shown as buy/sell) |
|---|---|
| Common ground, never bought by traders | GRASS 2/0, DIRT 2/0, STONE 4/0, SAND 2/0, GRAVEL 2/0, CLAY 4/0, MUD 2/0, SNOW 2/0, ICE 4/0 |
| Wood family | WOOD 6/0, STALK 4/0, CAP 4/1, PLANK 2/0, ROOF 3/0, BACK WALL 1 |
| Ores | COPPER ORE 6, IRON ORE 10, SILVER ORE 16, GOLD ORE 24, GEM 80, COAL 6, NOVA ORE 40 |
| Bars | COPPER BAR 20, IRON BAR 34, SILVER BAR 54, GOLD BAR 80, NOVA BAR 130 |
| Gathered | FIBER 2, SHELL 6, WING 10, BONE 8, WISP 16, EMBER 20, SCALE 8, PEARL 60, CLOUD 4, GRAIN 6, GLOWCAP 20, COMPOST 2 |
| Seeds | TREE SEED 10, SPORE 30 |
| Food | BERRIES 4, ROOT 8, BREAD 11, STEW 15, BERRY PIE 35, MINER SOUP 45, SHELL BROTH 35, SNOW CONE 15, HATCH FEED 17 |
| Swords, shovels, axes, each | COPPER SWORD 50, IRON SWORD 170, SILVER SWORD 270, GOLD SWORD 400, NOVA SWORD 650 |
| Picks | COPPER PICK 150, IRON PICK 255, SILVER PICK 405, GOLD PICK 600, NOVA PICK 975 |
| Helms | COPPER HELM 100, IRON HELM 170, SILVER HELM 270, GOLD HELM 400, NOVA HELM 650 |
| Vests | COPPER VEST 150, IRON VEST 255, SILVER VEST 405, GOLD VEST 600, NOVA VEST 975 |
| Other tools | HAMMER 85, BOOMERANG 135, BOMB 16, HOE 30, WATER CAN 50, SLINGSHOT 18, FROST BOMB 18 |
| Power-ups | MUSHROOM 25, CAPE 420/60, FLOWER 450/60, ICE FLOWER 340/60 |
| Accessories | SWIFT SHOES 180, LANTERN 100, MINER CHARM 360, REED MASK 60, FROST CHARM 330 |
| Building | TORCH 4, BRICK 5, GLASS 5, STONE BRICK 6/0, FENCE 4/0, ROPE 2/0 |
| Furniture | DOOR 14, BED 30, CHEST 44, LAMP 11, SIGN 10, TOWN BANNER 240, TROUGH 40, NEST 25 |
| Stations | BENCH 16, FURNACE 24, ANVIL 220, COOK POT 95, CHARM TABLE 270 |

Fire seeds, ice seeds, eggs and boss gear can't be bought or sold.

### 5.4 Farming
| Crop | Days | Net yield per tile | Sells | Per 24 tiles per day | Seed |
|---|---|---|---|---|---|
| Berries | 1 | 2 | 2 | 96 | A berry |
| Root | 2 | 2 | 4 | 96 | A root (Rex, traders) |
| Grain | 2 | 3 | 3 | 108 | A grain (plains, Kingdom) |
| Glowcap | 3 | 1 | 10 | 80 | A glowcap; needs a dark place |
| Mushroom | 3 | 1 | 12 | 96 | Spore, 1 in 4 returned; mud in a dark place |
| Fire flower | 6 | 1 | 60 | see below | Fire seed: lava cave, stronghold 7 |
| Ice flower | 6 | 1 | 60 | see below | Ice seed: snowfield caches, 1 in 4 |

"Net" is after replanting. Flower seeds are used up, so 4 plants every 6 days bring 40 coins a day at most. The point of
growing flowers is wearing them.

### 5.5 Mining speed
Model: dig straight to the nearest vein through a 2-high tunnel, 4 ore per vein, 10 frames of aiming per block.

**Since 2026-12-22 (owner):** rock and ore take 24 times longer by hand (stone 8 s, copper 12 s). The WOOD PICK is the first tool
and mines stone in 20 frames, so read "by hand" below as "with the wood pick".
**Since 2026-12-23 (owner):** nothing is refused for lack of a tool. A weapon, or a pick below the ore's tier, takes
`hardness x 24 x (1 + missing tiers)` frames: iron by hand 32 s, gem with a copper pick 128 s. No text labels at the pointer.

| Ore, with the pick you have then | Tunnel to next vein | Frames per vein | Ore per minute | Planned (half) |
|---|---|---|---|---|
| Copper, by hand | 10 tiles | 760 | 19 | 9 |
| Copper, copper pick | 10 | 500 | 29 | 14 |
| Iron, copper pick | 14 | 680 | 21 | 10 |
| Silver, iron pick | 18 | 680 | 21 | 10 |
| Gold, silver pick | 22 | 760 | 19 | 9 |
| Gem, gold pick | 47 | 1,420 | 10 | 5 |
| Nova, gold pick | 25 | 812 | 18 | 9 |

Half speed allows for walking, fights and wrong turns.

**Bars per tier:** pick 6, sword 4, helm 4, vest 6: 20 bars or 60 ore, about 6 minutes of mining. Copper is 18 bars, 54
ore. Axe and shovel add 8 bars (copper 4).

### 5.6 Coins per in-game day
One player; 4 minutes of mining (40 ore), half the ore kept for gear; 24 crop tiles; 25 kills; 1.5 traders visited.

| Stage | Purse x 1.5 | Ore sold | Crops | Traded | Kills | Raids, averaged | Coin blocks | **Per day** |
|---|---|---|---|---|---|---|---|---|
| 0 keys, copper | 150 | 20 x 3 = 60 | 96 | 150 (capped) | 35 | 10 | 10 | **205** |
| 3 keys, silver | 330 | 20 x 8 = 160 | 96 | 256 | 75 | 20 | 10 | **361** |
| 5 keys, gold | 450 | 20 x 12 = 240 | 96 | 336 | 115 | 27 | 10 | **488** |
| 7 keys, nova | 570 | 20 x 20 = 400 | 96 | 496 | 132 | 35 | 10 | **673** |

- **Raids:** 1 night in 5 [Code], 7 raiders on average [Code]. At 3 keys: 75 + 10 + 7 x 2 = 99, divided by 5 = 20.
- **Farming against mining:** 96 a day against 60-120 for all of a day's copper. Equal early; mining wins later, and
  farming keeps its use through food, compost and power-ups.
- **Kills can't be farmed:** the spawn rate allows at most 52 surface spawns a day (22 by day, 30 at night) [Code].

| Stage | Buying this tier's pick, sword, helm and vest | Days of income |
|---|---|---|
| 0 keys | Copper: 150 + 50 + 100 + 150 = 450 | 2.2 |
| 3 keys | Iron: 255 + 170 + 170 + 255 = 850 | 2.4 |
| 5 keys | Silver: 405 + 270 + 270 + 405 = 1,350 | 2.8 |
| 7 keys | Gold: 600 + 400 + 400 + 600 = 2,000 | 3.0 |

Traders are one tier behind what a player can mine, so buying is a shortcut for catching up, not the main path.

**Other places coins go:** smith steps, seeds, relationship gifts, town growth, fines, and death (10%, 25% or 50%).

## 6. Progression by stronghold
| # | Boss | Have by now | Reward | How it changes play |
|---|---|---|---|---|
| 1 | Giant Goomba | Copper sword, helm and vest; 5 berries | **Heavy boots** | Stomps do 2. Down in the air is a ground pound that breaks soft blocks 2 wide |
| 2 | Iggy | Iron pick, sword, armor | **Bounce cap** | Place one springy cap for 10 seconds: a 5-tile jump, 8 with jump held. Reusable tool |
| 3 | Morton | Iron set, reed mask, stew | **Tide charm** | Breathe under water; dig and swim there at full speed |
| 4 | Lemmy | Silver sword and armor, slingshot or boomerang | **Cloud jar** | Throw a 5-tile cloud bridge into open air for 8 seconds; 10-second cooldown |
| 5 | Ludwig | Silver set, torches, stew | **Ghost lamp** | Light radius 10 while worn; shows hidden doors and buried caches; ghosts take double damage |
| 6 | Roy | Gold pick, sword, armor; cape or flower | **Wide glove** | Picks and shovels break 3 x 3, at the time of the hardest block |
| 7 | Wendy | Gold set, power-up, frost charm or snow cones, pie | **Ember cloak** | No lava damage; walk on lava like ground |
| Gate | Larry | Nova sword, helm and vest | **Last light** | Once a day, a deadly hit leaves you at 6 HP |
| End | Bowser | Nova set, power-up, shell broth, pies | **Trowel** | Reach 10, no placing delay, places 3 blocks in a row: you become a builder |

- **Everyone gets the reward.** Like the keys, each player in the world can collect one, and a later joiner gets it from
  the guide. It takes one bit per boss per player.
- **Slots:** boots, tide charm, ghost lamp, wide glove, ember cloak and last light are accessories, 2 worn at a time, so
  players pick two for the job. The bounce cap, cloud jar and trowel are hotbar tools.
- **Not required for later strongholds,** so any order stays possible. Lava-heavy rooms may be easier with one.
- **No stone pick exists** [Code], though STORY §2 mentions one. Copper is the first tier; stronghold 1 is set for it.
- **Gem and nova rule.** Capes and flowers need a gem, and gems need a gold pick, so they arrive for stronghold 6.

## 7. Worked examples

### 7.1 The first hour (6 in-game days)
| Real time | Goal | Arithmetic |
|---|---|---|
| 0-3 min | Wood, bench, furnace | 7 mushroom trees: 28 stalks, 7 caps. 28 stone + 4 dirt = 592 frames of digging, 15 s with aiming |
| 3-9 min | Copper gear | 60 ore = 20 bars: pick 6, sword 2, helm 4, vest 6, hoe 1, chest 1. 18 ore by hand at 9 a minute + 42 at 14 = 5 min |
| By 6 min | 12 torches before the first night | 3 coal + 3 stalks |
| 9-16 min | A valid house, 7 wide and 5 high | See below: 41 planks from 21 stalks, 3 caps, 6 fiber |
| 16-20 min | Field, bed, sleep | 12 berry tiles give 24 berries a day; sleeping fills HP |
| 20-30 min | Iron from row 180 | Pick 6 + anvil 4 + sword 4 = 14 bars = 42 ore, about 4 min of mining |
| 30-45 min | Find and clear stronghold 1 | 150-350 columns from the start (STRONGHOLDS §3.1), under a minute at a run; 1 min for the boss |
| 45-60 min | Iron helm and vest, first trades | 10 bars = 30 ore, 3 min. Day 6 leaves about 205 coins a day |

- **House:** floor 7 planks; walls 4; roof 7 pieces = 2 crafts = 4 planks + 2 caps; back wall 15 = 8 crafts = 8 planks;
  door 6; bed 4 + 1 cap + 6 fiber; chest 8. Total 7 + 4 + 4 + 8 + 6 + 4 + 8 = 41 planks.
- **Stalks:** 21 planks' worth + 3 torch + 1 hoe = 25 of 28. **Caps:** 3, and the other 4 make the worn mushroom.
- **Fiber:** 2 + 4 armor + 6 bed = 12, from 6 tufts, about 80 columns of walking.

### 7.2 Stronghold 1
Copper sword 2, copper armor 2, 5 berries, one player.
- 24 HP / 2 = 12 hits, 6 openings, 60 seconds.
- A slam does 6 - 2 = 4, so 5 slams kill. Berries heal 2 each: 10 HP, 2 to 3 more mistakes. A new player can take 7.
- **No gear at all:** stomps do 1 x 2 = 2, the same 12 hits, but 4 hits kill. Hard but fair.
- **Four players:** 67 HP = 34 hits, 9 each, 5 openings, 52 seconds.

### 7.3 Stronghold 7
Gold sword 6, gold armor 5, cape or flower, frost charm, 3 berry pies, one player.
- **Getting ready:** pick 6 + sword 4 + helm 4 + vest 6 = 20 gold bars = 60 ore, under 7 minutes at 9 a minute.
- 156 HP / 6 = 26 hits, 13 openings x 10 s + 20 s = 150 seconds.
- A heavy attack does 13 - 5 = 8: 3 kill. A touch does 5: 4 kill. Shell broth makes them 7 and 4: 3 and 5.
- In 150 seconds the eating delay allows all 3 pies (30 HP), so about 6 heavy hits in total.
- Lava does 1 HP per half second with the charm: a 3-second fall costs 6 HP, against 12 without it.
- **Four players:** 436 HP = 73 hits, 19 each, 10 openings, 120 seconds.
- **Under-geared (silver sword 4, armor 4):** 39 hits, 20 openings, 220 seconds, and 3 heavy hits kill. Possible, not wise.

## 8. Item ids and code limits

### 8.1 Ids
[Code]: the registry now ends at **70** (`kOwItemIdMax`), because the story keys are merged. 60 is the highest
non-key id. Names are at most 12 letters.

| Ids | Items |
|---|---|
| 23, 31 | 23 WOOD, 31 NOVA ORE (the two free ids below 64, kept for natural blocks that need fast digging) |
| 52-57 | PLANK, ROOF, BACK WALL, DOOR, BED, CHEST (tiles today; they need item rows) |
| 71-75 | 71 NOVA BAR, 72 NOVA SWORD, 73 NOVA SHOVEL, 74 NOVA AXE, 75 NOVA PICK |
| 76-85 | 76 COPPER HELM, 77 IRON HELM, 78 SILVER HELM, 79 GOLD HELM, 80 NOVA HELM, 81 COPPER VEST, 82 IRON VEST, 83 SILVER VEST, 84 GOLD VEST, 85 NOVA VEST |
| 86-89 | 86 HOE, 87 WATER CAN, 88 SLINGSHOT, 89 FROST BOMB |
| 90-98 | 90 FIBER, 91 SHELL, 92 WING, 93 BONE, 94 WISP, 95 EMBER, 96 SCALE, 97 PEARL, 98 CLOUD |
| 99-109 | 99 STONE BRICK, 100 FENCE, 101 LAMP, 102 SIGN, 103 ROPE, 104 ANVIL, 105 COOK POT, 106 CHARM TABLE, 107 TOWN BANNER, 108 TROUGH, 109 NEST |
| 110-121 | 110 BERRIES, 111 ROOT, 112 GRAIN, 113 GLOWCAP, 114 BREAD, 115 STEW, 116 BERRY PIE, 117 MINER SOUP, 118 SHELL BROTH, 119 SNOW CONE, 120 HATCH FEED, 121 COMPOST |
| 122-126 | 122 TREE SEED, 123 SPORE, 124 FIRE SEED, 125 ICE SEED, 126 ICE FLOWER |
| 127-131 | 127 SWIFT SHOES, 128 LANTERN, 129 MINER CHARM, 130 REED MASK, 131 FROST CHARM |
| 132-140 | 132 HEAVY BOOTS, 133 BOUNCE CAP, 134 TIDE CHARM, 135 CLOUD JAR, 136 GHOST LAMP, 137 WIDE GLOVE, 138 EMBER CLOAK, 139 LAST LIGHT, 140 TROWEL |
| 141-143 | 141 SPOTTED EGG, 142 WOOD PICK, 143 PIPE |

Put tile-only ids (liquids, puzzle looks) at **160 and up**. Free below 64 are only 23 and 31.

### 8.2 Limits
1. **Tiles and items share numbers, and two already clash:** tile 64 (plant) and 65 (bush) are items KEY 1 and KEY 2. It is
   harmless only while plants can't be mined. Move both tiles before plants drop anything.
2. **The 64-bit `fast_on` mask.** Any block with id 64 or more digs at bare-hand speed with every tool. Replace the mask
   with a small "soft, wood, stone" group on each block row. Until then new blocks need hardness 15 or less.
3. **Tier 5 breaks the smith.** Upgrades assume result = item + 1 and bar = 33 + tier - 2. A gold shovel + 1 is a copper axe,
   and bar 36 is a copper sword. Use a small next-tier lookup.
4. **Prices are 8-bit,** at most 255. Prices here reach 975, so use 16 bits, and a separate sell price.
5. **Boss HP needs 16 bits.** `spr_hp` is 8-bit; Bowser with 4 players has 896. Keep it in the boss state.
6. **Crafting room.** An empty slot counts as room for 1 item, so 4 torches need 4 empty slots. Count a full stack.
7. **Player-placed chests would roll free loot.** `OwChestOpen` rolls loot for any chest it hasn't seen. Placing one must
   add an empty record. The table holds 512 chests and never drops one, so refuse placing when it is full.
8. **Saves:** armor isn't saved, the equip check accepts only power-ups, and new slots need a new save version.
9. **Recipe list:** 83 recipes in one up/down list is too long. Group by station.
10. **Stations are an 8-bit mask,** so at most 7. This uses 5.
11. **Structure tiles 52-58** drop nothing and are bomb-proof wherever they are. Player-placed ones must drop themselves and
    follow the normal bomb rule; protection should come from the village, not the tile.
12. **Most materials can't be placed.** Placing needs a block kind and a map16 number. Bench, furnace and brick have no
    number; sand, gravel, clay, mud, snow, ice and coal are "material" kind. Only grass, dirt, stone and glass place
    today. Make bench, furnace, brick and every common ground block placeable. Raiders also target only placeable blocks.
13. **Wild plants don't grow back.** Berries, roots and grain can be farmed, so this is fine. Don't add a regrowth table.
