# What is left to design and build (2026-12-22)

Checked against the design docs and the code of the installed build (`ow/int-1222`, ceed9d0), by reading, not by a
play test.
- **[D]** needs a design decision or document first.
- **[B]** is designed well enough to write a ticket and build.
- **[A]** needs original art.

## 0. Gaps in what is already built
These make the world feel emptier than the docs suggest. Fix them first.
- [ ] **[B] One enemy table everywhere.** `OwSpawnGameStep` always passes "plains, not underground" to `OwSpawnPick`, so
      only Goombas, green Koopas and Rexes spawn. The forest, desert, snow and cave tables exist but are never used.
- [ ] **[B] No spawns inside caves.** The spawner only uses the air above the first solid row of the window.
- [ ] **[B] Underground biomes have no effect in the world.** The biome map places root hollow, mushroom grotto, flooded
      maze, ghost cellar, castle ruins and lava cave, but the generator doesn't read them. Six of the seven
      strongholds are meant to sit in them.
- [ ] **[B][A] Generated decorations that are dropped:** lava, water, pipes, brick columns, floating blocks and coin
      rows. Only bushes, plants and Kingdom trees reach the world.
- [ ] **[B] Torches do nothing.** They are sold and found in chests, but can't be placed and give no light.
- [ ] **[B] Armor is always 0.** The damage code subtracts it, but nothing grants it and it isn't saved.
- [ ] **[B] Unmerged work:** 080 story state, 081 castle stone and 083 puzzle parts. 139 raid HUD was paused with no
      commits or changes.

## 1. Bosses
- [ ] **[D] Boss design sheet, one per boss:** HP, phases, attacks and their warnings, arena layout, weak point, music,
      reward, and scaling for 1-4 players. Today each boss is one line in STORY.md §2.
- [ ] **[B] 084 Hybrid boss framework:** phases, attack scripts, summons, boss HP bar, key drop, reset when all die.
- [ ] **[D] Arena rooms:** entering, leaving, death inside, late players waiting outside, and zones/rollback. Spike S12
      found every stock boss needs one, and estimates 5-8 tickets.
- [ ] **[B] Hybrid bosses 1-4:** giant Goomba, Koopa captain, underwater leader (needs water), cloud guy.
- [ ] **[B] Arena bosses 5-6:** Big Boo and Reznor (need arena rooms).
- [ ] **[D] Boss 7:** Koopaling arena or an original hybrid (ST2 left it open until 079, which is now done).
- [ ] **[D] Bowser:** the final fight and what replaces the stock ending sequence.
- [ ] **[D] Mini-bosses** for ghost houses and side strongholds, and the raid captain.

## 2. Story
- [ ] **[D] Script:** opening, what each key means, lines after each boss, the ending, and life after Bowser.
- [ ] **[D] Finding strongholds:** how players learn where to go (guide NPC, map hints, signs). The guide's current line
      is a placeholder: "Still charting that trail."
- [ ] **[D] Quests:** whether villagers give tasks, and how they are tracked and rewarded. Nothing is designed.
- [ ] **[D] How the story is told:** text boxes only, or staged scenes. Online, who sees them and whether play pauses.
- [ ] **[D] The creep (Phase 8):** Bowser's power spreading across the land. Decide if it still fits beside the seven
      keys and raids, then its speed, what it converts and how to push it back.
- [ ] **[B] Story-aware dialogue:** lines that react to keys, raids and residency. Each role has four lines today.

## 3. Strongholds and puzzles
- [ ] **[D] Seven floor plans** plus Bowser's castle: rooms, puzzle order, checkpoints, shortcuts, chests.
- [ ] **[B] 082 Prefabs and placement:** a room format, an authoring method, and placement from the seed.
- [ ] **[D] Remaining puzzle parts:** water and lava level, bounce caps, vanishing platforms, fake doors, Boo lights,
      crushers. 083 covers switches, doors, keys, push blocks and timed platforms.
- [ ] **[D] Anti-cheese rules:** bombs, cape flight, placed blocks and digging around the outside.
- [ ] **[B] 085-087 the strongholds, 088 ghost houses and side strongholds, 089 Bowser's castle.**
- [ ] **[A] 090 art:** castle stone, puzzle blocks, doors, key icons.

## 4. World building
- [ ] **[D] Biome sheets:** for each surface family (plains, forest, sky, night, Kingdom), each cave biome and each
      depth layer: shape, blocks, plants, enemies, unique resource, landmark, hazard, background, music.
- [ ] **[D] Missing vision biomes:** desert and snow are only ground variants of plains. Star Road isn't in the biome
      map. Keep, promote or drop each.
- [ ] **[D] Liquids:** swimming, breath, lava damage, whether liquids flow, buckets, and lava meeting water.
- [ ] **[D] Landmarks and exploration rewards:** ruins, wrecks, buried rooms, shrines, treasure caves.
- [ ] **[D] Travel:** map screen, home pipe, warp to a friend, mounts (Yoshi is parked in G5). The world is about two
      million columns wide, so this matters.
- [ ] **[D] Light:** real darkness underground, torch radius, lanterns.
- [ ] **[D] Weather and events:** rain, snow, special nights. Optional.
- [ ] **[B] Slopes** in terrain (063). **[B][A]** Background walls (076), liquids art (077), decorations (078).

## 5. Resources
- [ ] **[D] Resource map:** where each material comes from, by depth and biome, and what each is for. Every biome needs
      a reason to visit it.
- [ ] **[D] Uses for dead-end materials:** gravel, snow, ice, stalk and cap are in no recipe.
- [ ] **[D] Wood:** a real wood item and planks. Axes chop mushroom stems, but no recipe takes the result.
- [ ] **[D] Enemy drops:** none exist. Decide drops per enemy, coins from enemies, and rare drops.
- [ ] **[D] Farming and food:** seeds, crops, cooking, healing items. Nothing is designed; decide if you want it.
- [ ] **[D] Tier above gold** for the deepest layer, strongholds 6-7 and Bowser.
- [ ] **[A] Item icons** for every material and tool, and coal art.

## 6. Tools, weapons and gear
- [ ] **[D] Armor:** pieces, slots, tiers, set bonuses, how it looks on the player.
- [ ] **[D] Accessories with effects:** for example boots, a magnet, a lantern, a breathing charm.
- [ ] **[D] Combat balance:** one table for weapon damage, enemy HP, boss HP and player HP. The best sword does 4 damage
      and the toughest enemy has 6 HP.
- [ ] **[D] More tools:** bow or other ranged weapon, grappling hook, bucket, fishing rod, hoe, ropes and ladders.
- [ ] **[D] Power-ups as gear:** which SMW power-ups become items beyond mushroom, cape and flower (star, balloon), and
      what earns them.
- [ ] **[D] Boss rewards:** a unique tool or ability per boss, so keys aren't the only prize.

## 7. Crafting and building
- [ ] **[D] Full recipe tree:** 30 recipes exist, with two stations (bench and furnace). Decide what each tier unlocks.
- [ ] **[D] More stations:** anvil, cooking pot, loom, a power-up workshop.
- [ ] **[B] Missing recipes:** torch, planks, door, bed, chest, roof, back wall. Players can't make furniture yet.
- [ ] **[D] Placeable furniture and storage:** player-built chests, beds, signs, lamps, decoration.
- [ ] **[D] Finding recipes:** all visible from the start, or learned from traders, chests and bosses.
- [ ] **[D] Building your own town (Phase 6):** valid rooms, NPCs moving in. Villages replaced Phase 7; decide if
      player-founded towns stay.

## 8. Villages and economy
- [ ] **[D] Reputation:** what raises it and what it unlocks. In the design, not in the code.
- [ ] **[D] Economy balance:** income per in-game day against prices, so coins stay useful.
- [ ] **[D] More roles and names:** farmer, builder, healer, travelling trader. There are four roles.
- [ ] **[B] Raid variety:** raiders by biome, a captain, harder raids as keys are collected.
- [ ] **[D] Defences:** guards, walls, gates, traps.

## 9. Player experience
- [ ] **[B] Start screen:** choose, name and delete worlds, and enter a seed. The mode only starts from the
      `--open-world SEED` command.
- [ ] **[D] First ten minutes:** starting items, first goal, teaching dig, place and craft.
- [ ] **[D] Death penalty:** G3's default (respawn, drop some coins) isn't confirmed or built.
- [ ] **[D] Difficulty settings,** including peaceful or creative modes.
- [ ] **[D] Music and sound:** themes per biome, night, village, raid and boss, and sounds for tools and crafting.
      The mode plays the boot level's music throughout.
- [ ] **[B] Character looks (C1-C4):** colours, accessories, customization screen.
- [ ] **[B] Touch controls** for dig, place, hotbar and inventory on iOS and Android.
- [ ] **[B] Mouse aiming** (043).

## 10. Online and engine
- [ ] **[B] Headless server and joining mid-game** (Phase 2b). Not built.
- [ ] **[D] Eight players** (PLAN 2.8b).
- [ ] **[B] Joiner save limit:** a joiner's world bundle is capped at 1 MiB (107).
- [ ] **[B] Crash-safe region saves** (107).
- [ ] **[B] Per-player zoom online, wide framings, phone performance** (094-100).
- [ ] **[B] Package `ow_terrain.dat`** for Android, iOS and desktop (093).

## Suggested order
1. **Fix section 0:** real biomes, cave enemies, liquids, torches; merge the story work.
2. **Write the shared design sheets:** resources and recipes, combat balance, biomes. Bosses and strongholds depend on
   their numbers.
3. **Build one full story slice:** 082, 084 and 085, giving stronghold 1 with its boss and key.
4. **Play-test that slice,** then design bosses and strongholds 2-7 from what it teaches.
5. **Arena rooms,** then bosses 5-7 and Bowser.
6. **Start screen, first ten minutes, music and touch controls** before sharing it widely.

## Decisions for the owner
1. Does the creep stay, or do raids and strongholds replace it?
2. Do you want farming and food?
3. Player-founded towns, or only joining generated villages?
4. Is armor visible on the character?
5. Boss 7: a Koopaling arena, or an original boss?
6. How harsh is death?
