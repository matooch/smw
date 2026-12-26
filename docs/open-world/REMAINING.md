# What is left to design and build (2026-12-22)

> **Out of date (2026-12-26).** Most of this is built. The current list is in [HANDOFF.md](HANDOFF.md) §6.

Checked against the design docs and the code of the installed build (`ow/int-1222`, ceed9d0), by reading, not by a
play test.
- **[D]** needs a design decision or document first.
- **[B]** is designed well enough to write a ticket and build.
- **[A]** needs original art.

**Numbers and biomes are now designed** in [BALANCE.md](BALANCE.md) and [BIOME_SHEETS.md](BIOME_SHEETS.md), which settle
most [D] items in sections 4-8.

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
- [ ] **[B] Boss 1:** giant Goomba (hybrid, no arena room needed).
- [ ] **[B] Bosses 2-7 and the castle gate:** the Koopalings. All need arena rooms (STORY §2).
- [ ] **[D] Bowser:** the final fight and what replaces the stock ending sequence.
- [ ] **[D] Mini-bosses** for ghost houses and side strongholds: Koopa captain, underwater swarm, cloud guy, Big Boo,
      Reznor. Also the raid captain.

## 2. Story
- [ ] **[D] Script:** opening, what each key means, lines after each boss, the ending, and life after Bowser.
- [ ] **[D] Finding strongholds:** how players learn where to go (guide NPC, map hints, signs). The guide's current line
      is a placeholder: "Still charting that trail."
- [ ] **[D] Quests:** whether villagers give tasks, and how they are tracked and rewarded. Nothing is designed.
- [ ] **[D] How the story is told:** text boxes only, or staged scenes. Online, who sees them and whether play pauses.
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
- [ ] **[B][A] Farming and food:** designed in [FARMING.md](FARMING.md), steps F1-F6.
- [ ] **[B] Yoshi:** raise several, keep them at home, permanent death. Spike F7 first, then F8.
- [ ] **[D] Tier above gold** for the deepest layer, strongholds 6-7 and Bowser.
- [ ] **[A] Item icons** for every material and tool, and coal art.

## 6. Tools, weapons and gear
- [ ] **[D][A] Armor:** pieces, slots, tiers, set bonuses. A mock-up on the character comes first; the owner wants to see it.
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
- [ ] **[B] Founding towns and blueprints:** designed in [RELATIONSHIPS.md](RELATIONSHIPS.md), steps R5, R6, R8, R9.

## 8. Villages and economy
- [ ] **[B] Relationships:** personality, gifts, levels, permanent death, friends in fights, jobs. Designed in
      [RELATIONSHIPS.md](RELATIONSHIPS.md), steps R1-R4 and R7.
- [ ] **[D] Economy balance:** income per in-game day against prices, so coins stay useful.
- [ ] **[D] More roles and names:** farmer, builder, healer, travelling trader. There are four roles.
- [ ] **[B] Raid variety:** raiders by biome, a captain, harder raids as keys are collected.
- [ ] **[D] Defences:** guards, walls, gates, traps.

## 9. Player experience
- [ ] **[B] Standalone app and start screen:** [CONTROLS.md](CONTROLS.md) steps A1-A4. Today the mode only starts from the
      `--open-world SEED` command.
- [ ] **[B] PC controls:** mouse aiming, WASD, triggers, rebinding. [CONTROLS.md](CONTROLS.md) steps I1-I5.
- [ ] **[D] First ten minutes:** starting items, first goal, teaching dig, place and craft.
- [ ] **[B] Death penalty and difficulty:** proposed in STORY §4b.
- [ ] **[D] Music and sound:** themes per biome, night, village, raid and boss, and sounds for tools and crafting.
      The mode plays the boot level's music throughout.
- [ ] **[B] Character looks (C1-C4):** colours, accessories, customization screen.

## 10. Online and engine
- [ ] **[B] Headless server and joining mid-game** (Phase 2b). Not built.
- [ ] **[D] Eight players** (PLAN 2.8b).
- [ ] **[B] Joiner save limit:** a joiner's world bundle is capped at 1 MiB (107).
- [ ] **[B] Crash-safe region saves** (107).
- [ ] **[B] Per-player zoom online, wide framings** (095-099).

**Not planned for now:** touch controls and mobile (owner, 2026-12-22).

## Build order (2026-12-22)
1. **Section 0:** merge the story work, real biomes, cave enemies, liquids, torches.
2. **PC controls (I1-I4).** Early, because it changes the online input format and how every tool aims.
3. **Standalone app and start screen (A1, A2).**
4. **Saved villagers and relationships (R1-R3), eating and basic farming (F1, F2).**
5. **Stronghold 1:** 082, 084, 085, with the giant Goomba, its key and the death rules. Play-test it.
6. **Arena rooms,** then the Koopalings, one stronghold at a time.
7. **Towns, jobs and blueprints (R4-R9),** and the rest of farming.
8. **Bowser's castle, music, first ten minutes, polish.**

The resource, combat and biome sheets are written alongside steps 1-3, before anything needs their numbers.

## Still to decide
See "Still open" at the end of [QUESTIONS.md](QUESTIONS.md).
