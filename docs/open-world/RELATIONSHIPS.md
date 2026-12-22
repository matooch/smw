# Villagers: personality, relationships, work and towns

Owner's direction (2026-12-22). Each villager has a personality generated from the seed. If they die, they are gone and
so is the relationship. Players can attack villagers, but the village turns on them. Close villagers fight beside you, give items, trade cheaper, and may farm or build for you.
Players can found their own towns. Defaults marked ⓓ.

## What exists
Villagers have a name, a role and a daily walk, all worked out from the seed each frame. **Nothing about them is saved,**
and they can't be hurt. Everything below needs a saved record per villager who has been met, moved or died.

## 1. Personality
- **From the seed:** two traits, one liked gift, one disliked gift, and a favorite time and place.
- **Traits** ⓓ: brave, timid, cheerful, gruff, greedy, generous, curious, lazy, hard-working, night owl.
- **They do something.** Brave ones join raids earlier. Timid ones never fight but craft better gifts. Greedy ones
  bargain hard, then pay well. Lazy ones work slower.
- **Voice:** each trait has its own lines, so two smiths don't sound alike.

## 2. Relationship
Kept **per player** ⓓ, from 0 to 100, saved with the world.

| Level | Points | What it unlocks |
|---|---|---|
| Stranger | 0 | Normal prices, short lines |
| Acquaintance | 20 | Personal lines, 5% better prices |
| Friend | 45 | Small gifts, 10% better prices, simple jobs |
| Close friend | 70 | Fights beside you, 15% better prices, rare gifts, building jobs |
| Best friend | 90 | One unique item or recipe, will move to your town |

- **Goes up:** first talk each day, liked gifts, trading, finished requests, saving them in a raid.
- **Goes down:** disliked gifts, breaking their house, leaving them to be hurt. It doesn't fade with time ⓓ.
- **Price cuts** replace the flat 10% resident discount; they don't add to it.

## 3. Danger, fighting and death
- Villagers have HP. Enemies, raiders **and players** can hurt them.
- **Villagers can fight.** Each has a combat skill from the seed and their traits. Brave ones and guards fight, others
  run home at low HP, and timid ones always run.
- **Death is permanent.** Their relationship with every player ends. A small marker stays by their house, and friends
  mention them.
- **An empty house** gets a new villager with a new personality after 5 in-game days ⓓ, so villages don't die out.
- Raids happen only when a player is near, so no one dies unseen.

### If a player attacks a villager ⓓ
| What you did | What happens |
|---|---|
| First hit | A warning. Your relationship with them drops; anyone who saw it likes you less |
| Hit again | The village turns on you: shops and jobs stop, fighters attack, the rest hide |
| Killed someone | As above, and their friends never fully trust you again |

- **It is per player.** Online, the village turns only on the attacker, and friends beside them stay welcome.
- **Your home there** stays yours, but you can't sleep or respawn in it while the village is hostile.
- **Making peace:** pay a fine or defend them in a raid. A killing costs far more, and it never brings anyone back.
- **Accidents:** stray bombs and thrown tools count, but one hit only gives the warning.
- **Host setting:** "players can hurt villagers", on by default, so a host can protect a shared world.

## 4. Jobs
| Job | What they do | Needs |
|---|---|---|
| Farm | Plant, water and harvest a marked field into a chest | Friend, a field and a chest |
| Gather | Bring back common materials once a day | Friend |
| Guard | Patrol at night and fight | Close friend, a weapon |
| Build | Build a blueprint from materials in a chest | Close friend |

- One job per villager, assigned by talking to them. They keep their sleep and their day.
- **Far from every player,** work is caught up from the clock when someone returns, limited by the materials in the
  chest. The result must be the same on every machine.

## 5. Blueprints
1. **Make one:** select an area you built (up to 24 × 16 tiles ⓓ) and save it, or use a ready-made house from a trader.
2. **Place it:** a see-through preview snaps to the grid. Red tiles are blocked.
3. **Supply it:** the list shows what the chest still needs.
4. **They build it:** bottom up, a few blocks a minute, stopping when materials run out.
- Never copies chest contents, protected blocks or story blocks. Only the owner of the town or house can place one.
- Blueprints are saved per player and can be used in any world ⓓ.

## 6. Founding a town
1. Place a **town banner** outside any village. It claims an area and gets a name.
2. Build **valid houses:** closed walls, a back wall, a door, a light and a bed.
3. Villagers move in: travelers, and best friends you invite.
4. The town grows by level, from residents, food and safety. Each level unlocks a shop, a job slot or a building.
- Player towns are raided too, harder as they grow. Walls, gates and guards matter.
- Online, a town has one founder who can give others the right to build.

## Build order
| Step | Work | Depends on |
|---|---|---|
| R1 | Saved villager records, personality from the seed | — |
| R2 | Relationship points, gifts, levels, prices, lines by trait | R1 |
| R3 | Villager HP, fighting and fleeing, permanent death, replacements, hostile villages | R1 |
| R4 | Friends fight in raids | R2, R3 |
| R5 | Placeable furniture and valid-house check | recipes |
| R6 | Town banner, moving in, town levels | R3, R5 |
| R7 | Farm and gather jobs | R2, FARMING F2 |
| R8 | Blueprints: capture, preview, build by hand | R5 |
| R9 | Villagers build blueprints | R7, R8 |

R7 and R9 carry the most risk: work done far from players has to match on every machine.
