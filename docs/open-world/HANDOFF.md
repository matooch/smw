# Handover: Super Mario Biome (open-world mode)

Written 2026-12-26. Start here if you are taking over the planning or the building. Nothing outside this repo is needed, except the game
assets (see "Set up").

**In one paragraph:** a Terraria/Minecraft-like open world inside a C port of Super Mario World, with local and online co-op (rollback).
"Super Mario Biome" is a working title. The world, crafting, villages, towns, farming, Yoshis, seven strongholds, Bowser's castle and the
ending are built. The newest build passes every automatic check, but **nobody has reviewed all of it or played its new parts by hand**.

## 1. Do this next

1. **Review the newest build**: everything on `ow/239-last-lane` that isn't on `ow/int-1222` (58 commits, tickets 193-198 and 210-246).
   Look hardest at saved and shared state (`ow_save.c`, `ow_saveio.c`, `ow_zones.c`, `ow_mode.c`) and `coop.c`. Fix what you find.
2. **Ask the owner about the hearts.** New players start with 5 hearts (ticket 216) and a Boo takes 2.5, so two hits kill. The test script
   for ghost house three now dies there. Either lower enemy damage or keep it: it's the owner's choice.
3. **Let the owner play it.** Section 5 lists what only a person can judge.
4. **When the owner says yes:** merge into `ow/int-1222`, back up the saves and install. Builds before save version 64 can't open worlds that
   the new build has saved.
5. Then continue with section 6.

## 2. Repo and branches

`matooch/smw` (public) is a fork of `snesrev/smw`. The open world is a set of branches in it, not a separate repo. No pull requests are open.

| Branch | On GitHub | What it is |
|---|---|---|
| [`ow/239-last-lane`](https://github.com/matooch/smw/tree/ow/239-last-lane) | yes, `0b7576f` | **Newest game.** Save version 64, online protocol 114. Contains all of `main` (531 commits ahead) and all of `ow/int-1222`. Start new work here |
| [`ow/int-1222`](https://github.com/matooch/smw/tree/ow/int-1222) | yes, `6089155` | Last build the owner accepted; installed on the Mac. Save 43, protocol 78 |
| [`claude/open-world-plan-e32985`](https://github.com/matooch/smw/tree/claude/open-world-plan-e32985) | yes | **The plans: this folder**, the tickets and the check scripts. It has no current game code. The game branches carry an old copy of a few of these documents: ignore that copy |
| [`main`](https://github.com/matooch/smw/tree/main) | yes | The game without the open world |
| [`ow/191-jobs-blueprints`](https://github.com/matooch/smw/tree/ow/191-jobs-blueprints) | yes | Merged, nothing left in it |
| [`feat/simultaneous-coop`](https://github.com/matooch/smw/tree/feat/simultaneous-coop), [`feat/online-ux`](https://github.com/matooch/smw/tree/feat/online-ux) | yes | Co-op and online work. Both are contained in the newest game |
| `feat/open-world` | Mac only | The original integration branch. Old, contained in the newest game |
| about 190 `ow/NNN-*` branches | Mac only | One per ticket. All contained in the newest game, except those below |

**Mac-only branches with work that isn't in the game** (each has a worktree `~/Github/smw-ow-NNN`):

| Branch | What it holds |
|---|---|
| `ow/023-spike-view-camera` | Experiment and note: a camera per online player |
| `ow/033-spike-vertical` | Experiment; its result is in [S5](spikes/S5-vertical.md) |
| `ow/045-spike-ground` | Experiment; its result is in [S6](spikes/S6-ground-pieces.md) |
| `ow/093-bundle-terrain-pack` | Terrain pack in the phone and desktop packages. Needed only for packaging |
| `ow/109-coins` | An early version of coins. Coins are in the game; compare before deleting |
| `ow/151-armor-mockup` | The armor mock-up; the owner chose helm and vest, built in 173 |
| `ow/163-spike-yoshi` | Experiment; its result is in [F7](spikes/F7-yoshi.md) |

Worktrees 004 and 097 also hold a small uncommitted change each.

**Suggestion, not decided:** after the review, put the game on one clearly named branch (for example `super-mario-biome`) and bring this
folder's documents onto it, so that game and plans are together.

## 3. Rules that always apply

- **Never commit anything made from the ROM**: `smw_assets.dat`, ROMs, saves, screenshots, recorded sound. The repo is public.
- **Push, merge into an accepted branch, install or open a PR only when the owner says so**, each time.
- **Never run `make clean`**: it deletes `smw_assets.dat`.
- **The game is deterministic and is rolled back online.** No clock, `rand`, float or local setting in simulation code. Everything that
  changes play lives in `g_ow` and is saved, hashed and carried by the zones. The recipe with every place to change is in
  [QWEN.md](QWEN.md) ("How to add saved, shared state").
- **Raise `kOwSaveVersion`** (`src/ow_save.h`) when the world file changes, and keep loading the older versions it loads now. **Raise
  `kProtocolVersion`** (`src/coop.c`) when play or state changes.
- **Old worlds keep their ground.** Changes to generated terrain or to who lives where apply only to new worlds, through the rules number
  (`kOwRulesNow` in `src/ow_world.h`, now 1). Raise it to 2 for the next terrain change. Exception so far: a new
  ghost house may appear in an old world, only on ground nobody changed.
- **Line endings differ by file.** Check with `file` and keep what is there (the list is in [QWEN.md](QWEN.md)).
- **Art is original**, shaded like the original game: [ART.md](ART.md), [TILESET_PIPELINE.md](TILESET_PIPELINE.md).
- **Owner's wishes that are easy to miss:** no text at the pointer; the Nintendo button layout by position on every controller (Y run,
  B jump, A spin jump, X bag); any block can be hit with any tool, only slowly; PC only, no phone work.

## 4. Set up, build and check

```bash
git clone https://github.com/matooch/smw.git && cd smw && git switch ow/239-last-lane && git worktree add ../smw-plan claude/open-world-plan-e32985
```

1. Install a C compiler, make, python3 and the SDL2 development package.
2. Copy `smw_assets.dat` from the owner into the game folder (never from the internet).
3. Build and play a new world: `make -j8 && ./smw --open-world 5150`. Without a number the start screen opens.
4. After every change, run the check from the plans folder (about 2 minutes; it must end with `check ok`):

```bash
../smw-plan/tools/ow-check.sh .
```

[ow-check.sh](../../tools/ow-check.sh) builds without warnings, runs all unit tests and plays the game alone and with two players without a
window. For your own test games use [ow-runs.sh](../../tools/ow-runs.sh) with the switches in [DEBUG.md](DEBUG.md). In the game, `~` opens a
command prompt (`give`, `spawn`, `tp`, `boss`, `time`).

**This build has not been compiled on Linux or Windows yet.** `-Werror` is on, so gcc may stop at new warnings: fix the cause.

**Where things are:** all open-world code is in `src/ow_*.c`. `ow_mode.c` runs the mode, `ow_gen2.c` and `ow_village.c` make the world,
`ow_zones.c` keeps far-apart players in separate simulations, `ow_save.c` and `ow_saveio.c` save, `ow_hud.c` draws the screens, `ow_fort*.c`
are the strongholds. Rooms are text files in `assets/forts/`, checked and compiled by `assets/forts/build.py`.

## 5. Built, but not tested

**By a person (feel, difficulty, sound):** chasms and chambers; the five ghost houses; spikes and fall damage with 5 hearts; quests; the
filling village; flowing water; split screen with real controllers, including unplugging one.

**Never shown in a test game:**
- Joining online: after changing a world's difficulty, during water flow, with new settlers, in ghost houses four and five.
- Two players in ghost houses four and five. With two local players, scripts 219 and 221 only reach their first step.
- Death: in a chasm; far from home in a loaded world; after sleeping in a bed.
- The life heart from a stronghold; quest rewards with a full bag; the quest-done banner; two players talking about quests.
- Raids or villagers beside a chasm; water flowing into a chasm or a house; speed when a cave fills the screen.

**Known limits:** kills by shell, star or Yoshi don't count for quests. The edge arrow to a lost bag only works within 256 tiles. Worlds with
a save version below 5 don't load (the owner's world 1).

## 6. Plans: what exists and what is still to be made

### Finished designs

| Document | Covers |
|---|---|
| [VISION.md](VISION.md), [PLAN.md](PLAN.md) | The goal, the engine facts and the roadmap by phase |
| [QUESTIONS.md](QUESTIONS.md) | Every decision the owner made. **Newer than its text:** hearts start at 5 and grow to 10 (199, 216-219), not 10 forever |
| [STORY.md](STORY.md), [SCRIPT.md](SCRIPT.md), [BOSSES.md](BOSSES.md), [STRONGHOLDS.md](STRONGHOLDS.md) | Story, lines, fights, rooms |
| [BALANCE.md](BALANCE.md) | All numbers: items, recipes, damage, prices |
| [BIOMES.md](BIOMES.md), [BIOME_SHEETS.md](BIOME_SHEETS.md) | Biomes and what lives in them |
| [VILLAGES.md](VILLAGES.md), [RELATIONSHIPS.md](RELATIONSHIPS.md), [FARMING.md](FARMING.md), [TOOLS.md](TOOLS.md) | Villagers, towns, jobs, blueprints, crops, Yoshis, tools |
| [CONTROLS.md](CONTROLS.md), [UI.md](UI.md), [CHARACTERS.md](CHARACTERS.md) | Controls, screens, player looks |
| [ART.md](ART.md), [TILESET_PIPELINE.md](TILESET_PIPELINE.md) | How art is made |
| [tickets/README.md](tickets/README.md) | Every ticket. Rows 001-112 often show no status: they are built unless listed here |
| [REMAINING.md](REMAINING.md) | The to-do list of 2026-12-22. **Out of date**: most of it is built. Use the lists below |

### Designed, ticket still to be written

| Work | Plan |
|---|---|
| 088b: side strongholds (lookout, wreck, cloud nest) | [STRONGHOLDS.md](STRONGHOLDS.md), [088a](tickets/088a-ghost-houses.md) as the example |
| 089e: castle leftovers (friends on the roof, Bowser again every 7 days, vault notes, enemies in section III) | [STRONGHOLDS.md](STRONGHOLDS.md), [BOSSES.md](BOSSES.md), [089d](tickets/089d-castle-climb.md) |
| 171b: Yoshi traits, fleeing and rescue, raids on pens, selling eggs, names | [FARMING.md](FARMING.md) §4, [171a](tickets/171a-yoshi-raise-and-ride.md) |
| 152: art for the boss rooms and effects | [ART.md](ART.md), [BOSSES.md](BOSSES.md) |
| Items that can be made but have no effect yet: slingshot, ice flower, frost charm, reed mask (and the breath limit the mask is for) | [BALANCE.md](BALANCE.md) §3.1 and §4.1, [FARMING.md](FARMING.md) F6 |
| **First ten minutes:** the goal line, the arrow and the lessons (T2, T4). Players already start beside a village | [SCRIPT.md](SCRIPT.md) §2, §3 and §13 |
| Landmarks: crater, watchtower, caravan, frozen giant, elder tree, kite mast, camp, geode, cold forge. Only the star wells are built. New worlds only (rules 2) | [BIOME_SHEETS.md](BIOME_SHEETS.md) §5 |
| Fighting a beaten boss again | [SCRIPT.md](SCRIPT.md) §10, [BOSSES.md](BOSSES.md) |
| Player looks: own colours, hats, glasses, a screen to choose them (C1-C4) | [CHARACTERS.md](CHARACTERS.md) |
| Headless server, joining and leaving mid-game | [PLAN.md](PLAN.md) §2.8 and Phase 2b |
| Eight players | [PLAN.md](PLAN.md) §2.8b |
| macOS and Windows packages (A4) | [CONTROLS.md](CONTROLS.md) §2, branch `ow/093-bundle-terrain-pack` |
| Slopes in the terrain | [063](tickets/063-spike-slopes.md) |
| A zoom of its own for each online player (099) | [tickets/README.md](tickets/README.md), "Camera" |

### No design yet: plan these first

| Work | Questions the plan must answer |
|---|---|
| **Balance after the hearts change** | Enemy damage, armor and food in [BALANCE.md](BALANCE.md) were set for 10 hearts. Go through them for 5 |
| **Review of music and sound** | Which places and tools still have no sound or theme of their own? `ow_music.c` picks songs today |
| **Weather and special nights** (optional) | Is it only a look, or does it change play? |
| **More tools** (optional) | BALANCE leaves out bow, bucket and fishing rod on purpose. Is anything still missing, such as a grappling hook? |
| **Public release** | The title and characters are Nintendo's. A release needs an original name, and the game needs the player's own ROM |

## 7. How to work

1. Write a small ticket from [000-template.md](tickets/000-template.md): one visible result, the files to touch, checks that pass or fail.
   Numbers from 247 are free. Examples of a good size: [229](tickets/229-world-rules.md), [239](tickets/239-spikes.md).
2. Branch `ow/NNN-name` from the newest game branch, in its own worktree. Commit messages say `Ticket NNN: ...`.
3. Run `ow-check.sh`. For play or state changes add a two-player game and an online pair. For drawing, look at the picture.
4. Limit building a test situation to about 20 minutes. Then write down what you could not test; never claim it works.
5. Update the ticket's status, [tickets/README.md](tickets/README.md) and this page.

The tickets mention Codex, Qwen and Sonnet: these were the agents that did the work, and any agent can do it. Paths such as
`/Users/bigman/Github/smw-night` are the Mac's own tools; `tools/ow-check.sh`, `ow-runs.sh` and `ow-ptest.sh` replace them.
