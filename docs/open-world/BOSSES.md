# Bosses and mini-bosses

Design for tickets 084-089 (2026-12-22). Story: [STORY.md](STORY.md). Rooms around them:
[STRONGHOLDS.md](STRONGHOLDS.md). Lines: [SCRIPT.md](SCRIPT.md). **HP, damage and fight lengths: see
[BALANCE.md](BALANCE.md) §4.4.** This file gives behavior, timings and counts.

**[Stock]** was read in `smw_01.c` or `smw_03.c`; nobody has yet won a stock fight in this mode. **[Fact]** is about
the open-world code. The rest is a proposal. Speeds are pixels per frame at 60 fps.

## 1. Shared rules

### 1.1 Order
| # | Boss | Room type | Why here |
|---|---|---|---|
| 1 | **Bramblebrow**, the giant Goomba | In the world | Teaches HP, warnings and openings |
| 2 | Iggy | Tilting platform | Pushing: a fight with no HP |
| 3 | Morton | Closed hall | Watch the ceiling |
| 4 | Lemmy | Pipes | Find the real one |
| 5 | Ludwig | Wide hall | The one with no twin, in the middle |
| 6 | Roy | Closed hall | Morton's fight, harder: the walls close in |
| 7 | Wendy | Pipes | Lemmy's fight, harder: the lava moves |
| Gate | Larry | Tilting platform | Iggy's fight, harder, on a broken bridge |
| End | Bowser | Roof | Everything |

STORY's order stays. It teaches three stock room types in 2-4 and brings each back harder in 6, 7 and at the gate. The
arena work is therefore spread out, not all needed at once.

### 1.2 Entering
1. One player presses Use at the gate. A 5-second countdown shows for everyone in the stronghold.
2. When it ends, every living player in the lantern room goes in. Others stay out until the fight is over (ST4).
3. The gate closes. Nobody can act or be hurt for 60 frames. The boss name shows for 90.
4. Players outside can watch from the lantern room, through the zone view of a player inside.

### 1.3 Death, leaving and winning
- **One player dies:** the penalty in STORY §4b applies. They respawn at the lantern outside and wait. Their satchel lies
  outside the gate.
- **Everyone is dead or gone:** the fight resets. HP is full, minions vanish, the gate opens after 60 frames.
- **Disconnecting** counts as leaving. The boss doesn't get weaker.
- **Leaving on purpose:** hold "go home" in the menu for 3 seconds. No death penalty.
- **Winning:** the key is awarded on the frame HP reaches 0 (`OwStoryGiveKey`), so a crash or a last-second death can't
  lose it. If the last player and the boss fall on the same frame, the win counts.
- The key that floats down is only a picture of that award.

### 1.4 Hits and openings
- **Every attack has a warning,** with a pose and a sound: at least 30 frames for bosses 1-3, 24 for 4-6, 20 later.
- **An opening** is when the boss is stunned or busy. Hits do full damage. **Outside openings hits do half,** rounded
  down,
  at least 1.
- **An opening ends early** once every living player in the fight has landed 2 hits. This keeps BALANCE's "2 hits per
  opening" true for skilled players and fair for four.
- **One hit per player every 20 frames,** and one bomb hit per party every 90 (BALANCE §4.4).
- **Heavy attacks** are marked **H** below. Everything else uses the boss's touch damage.
- **Falling into lava or a pit** in an arena costs 4 HP (2 with a frost charm, 0 with the ember cloak) and returns the
  player to the entrance side, safe for 120 frames.
- **No random numbers from the original game's generator** in new code. Use fixed patterns or
  `OwHash3(seed, boss, attack count)`.

### 1.5 Tools and power-ups
| Item | In a boss fight |
|---|---|
| Stomp | Works on every boss unless listed. Double damage (BALANCE), and bounces the player |
| Sword | From the side and below. Short reach, so touching the boss is the risk. Bosses aren't knocked back |
| Hammer, boomerang, slingshot, fireball | From a distance. A returning boomerang can hit twice if 20 frames apart |
| Bomb | Allowed. Best placed where the boss will land |
| Frost bomb, ice ball | Slow a boss by half for 60 frames, once per 600. Never freeze it |
| Cape | The spin hits. Gliding helps against floor waves. No take-off |
| Bounce cap, cloud jar, trowel, placing, digging | Off in arenas and strongholds (STRONGHOLDS §4) |
| Food | Allowed. The 300-frame wait between meals is the limit |
| Yoshi, close friends | Wait outside. Friends help in raids and with Bowser (§10) |

### 1.6 Rewards
Besides the key, the vault chest gives each player the boss's item from BALANCE §6:

| Boss | Reward | Boss | Reward |
|---|---|---|---|
| Bramblebrow | Heavy boots | Roy | Wide glove |
| Iggy | Bounce cap | Wendy | Ember cloak |
| Morton | Tide charm | Larry | Last light, and full HP for everyone |
| Lemmy | Cloud jar | Bowser | Trowel |
| Ludwig | Ghost lamp | | |

Each player can take one of each. The chest waits for players who weren't there; the guide also hands them out (BALANCE).

### 1.7 More players
- **HP** grows by BALANCE's formula, set by who is inside when the gate closes. Speed and damage stay the same.
- **Minions per wave:** +0, +1, +1, +2 for 1, 2, 3 and 4 players.
- **The target** changes to the next living player, in player order, after every attack.
- Bosses never look at a camera or screen edge: players may have different views.
- Players can't hurt each other in an arena.

### 1.8 The boss framework (ticket 084)
**`OwBoss` records in `g_ow`,** kept for rollback and hashed. At most 4, one per zone.

```c
typedef struct OwBoss {
  uint8_t  kind, state, phase, step;      // kind 0 = none; step = place in the attack pattern
  uint16_t timer, attacks;                // frames left in the state; attacks so far
  uint16_t hp, hp_max;                    // 16 bits: Bowser's table reaches 896
  uint8_t  target, players, dead;         // players and dead are bit masks of global players
  uint8_t  hit_wait[4], open_hits[4];     // the 20-frame wait, and hits in this opening
  uint16_t bomb_wait, slow_wait;
  struct { int32_t x, y; int16_t vx, vy; uint8_t dir, alive; } body[2];  // 1/16 px, world position
  struct { int32_t x, y; int8_t vx; uint8_t kind, life; } shot[8];       // waves and thrown things
} OwBoss;
```
- **Bosses don't use the 12 sprite slots.** Those stay free for minions. Drawing and hit boxes belong to the framework.
- **A boss is a table:** states with a length, next state and action, and one attack pattern per phase.
- **Collision** is with the arena rectangle: floor, walls and ceiling.
- **Damage** goes through one function, `OwBossHit(boss, source, damage, player)`. Players are hurt through
  `OwPlayerHurt`.
- **HP bar:** above the hotbar, with the name and marks at phase changes.
- **The world window doesn't move** during a fight in the world. Arenas are at most 27 rows high.
- **A fight is never saved to disk.** Loading puts everyone at the lantern.
- **Story save:** `OwStoryState` has no place for the gate, Bowser, mini-bosses or rewards **[Fact]**. Add `gate_open`,
  `bowser_beaten`, a bit per mini-boss, and one reward bit per boss per player.

### 1.9 Arena rooms for stock bosses
Spike S12 found every stock boss needs its own room. Zones (117) already swap a whole game image per group of players,
so **an arena is a zone whose level is a stock boss room.**
1. On entry, make a zone with the players going in. Store each player's world position, stronghold and lantern.
2. Load the stock room: header, graphics, palette, sprite list, music, camera, Mode 7 setup.
3. That zone never moves its window, splits, merges, spawns or saves edits. Day and raids go on outside.
4. Catch every stock ending: `timer_end_level`, `misc_currently_active_boss_end_cutscene`, Bowser's end flag and player
   state 11. Call the win from §1.3 instead.
5. On leaving, remove the zone and put the players back in the lantern room.

There are at most 4 zones **[Fact]**, one per player, so an arena never needs a fifth.

**HP in stock rooms.** The stock code counts 3 hits. Keep that counter, but set it from the bar:
`count = 3 - ceil(3 × hp / hp_max)`. The stock code then changes speed at the same moments, whatever weapon was used. The
long stock hurt sequence plays only when a third is crossed; other hits just flash.

**Targets.** The co-op code already loads the nearest player for sprites **[Fact]**. Check it in the Mode 7 rooms.

**Build order:** pipe rooms first (no Mode 7), then the tilting platform, the halls, the roof. So Lemmy comes before Iggy
in the tickets, though not in the game.

## 2. Boss 1: Bramblebrow, the giant Goomba
A Goomba grown huge on stolen roots. He is slow and proud, always warns you, and at the end falls apart into two halves
who blame each other.

**Arena:** stronghold 1, room 8. Flat, 28 tiles wide (448 px) and 8 high (128 px).
```text
##############################
#                            #
#           .------.         #
#           | >  < |         #
            |  __  |          Y
  P1 P2     '-/--\-'          Y      Body 48 x 48 px. The gate closes behind the party
##############################
```

### 2.1 Body and hit rules
- **Whole:** 48 × 48 px. **Half:** 32 × 32 px. Position is the bottom centre.
- **Drawn** from the player's own ROM Goomba at run time, each pixel 3 × 3 (halves 2 × 2), as an overlay like the
  villagers. Nothing from the ROM is committed. The crown of brambles is original art (ticket 152).
- **Hurt box:** the picture, less 4 px on each side and 8 px at the top.
- **Stomp:** the player is moving down and their feet are in the top 16 px of the body. The player bounces. Any other
  touch hurts the player.
- **Openings:** Stun and Dizzy. Awake, his brambles stand up and hits do half (§1.4). Hits never interrupt an attack.
- **Can't be hurt** in Intro, Split and Beaten.
- A standing jump rises 67 px **[Fact]** and he is 48 px tall, so no run-up is needed.

### 2.2 States
Lengths in frames.

| State | P1 | P2 | P3, each half | What happens |
|---|---|---|---|---|
| Intro | 120 | — | — | Drops from the ceiling, lands at frame 40, shakes the screen for 24. Name shown |
| Walk | 120 | 90 | 90 | Walks to the target: 0.5, 0.75, 1 px |
| Crouch | 40 | 32 | 30 | **Warning.** Squashed to 2/3 height, dust, low growl. The landing spot is chosen on the last frame |
| Leap **H** | 48 | 48 | 40 | See 2.3. Height 54 px whole, 38 px half |
| Land | 12 | 12 | 8 | Screen shakes. Two floor waves start on frame 1 |
| Stun | 70 | 60 | 48 | Sits with his eyes closed. **Opening** |
| Tremble | 60 | 50 | — | **Warning.** Stamps; bark falls where Goombas will land |
| Call | 30 | 30 | — | Goombas drop from those spots |
| Scrape | — | 48 | — | **Warning.** Turns to the target and scrapes the floor 3 times |
| Charge **H** | — | ≤ 200 | — | Runs at 2.25 px until he hits a wall. Never turns |
| Dizzy | — | 90 | — | After the wall. **Opening** |
| Split | — | — | 90 | See 2.5 |
| Beaten | 150 | | | See 2.6 |

**Patterns,** repeated until the phase ends. A Walk comes before every attack.
- **P1:** Slam, Call. One opening every 500 frames.
- **P2:** Slam, Call, Charge, Call. Two openings in about 940 frames.
- **P3:** the halves take turns to Slam; the other walks at 0.5 px. One opening every 216 frames, one hit each.

Slam = Crouch, Leap, Land, Stun. Call = Tremble, Call. Charge = Scrape, Charge, Dizzy. A phase change waits for the
current attack to end.

**Against BALANCE:** 12 hits = 4 per phase. With both hits landed in every opening: 1,000 + 940 + 864 frames, plus 360 for
Intro, Split and Beaten = 53 seconds. BALANCE says 60 seconds, so about one missed opening fits.

### 2.3 Slam
- **Whole:** vertical speed starts at -4.5 px and gains 3/16 px per frame: 24 frames up, 24 down.
- **Half:** starts at -3.75 px: 40 frames in all.
- **Sideways speed** = distance to the landing spot ÷ leap length, at most 2.5 px (120 px whole, 100 px half). He stays
  inside the walls.
- **Floor waves:** one each way, 16 wide, 12 high, 2 px, for 64 frames (8 tiles). Halves: 40 frames. A wave hits each
  player once.
- **Avoid:** step away during the crouch, then jump the wave. Or run under him while he is in the air.

### 2.4 Call and charge
- **Call:** Goombas (sprite `0x0F`) fall from the ceiling: 2 in P1, 3 in P2, plus §1.7.
  - No more than 6 alive. If fewer places or sprite slots are free, fewer fall.
  - Spots: 64, 128, 192 px and so on from his body, on alternating sides, moved inside the arena. Never within 32 px of
    where a player stood when Tremble began.
  - Normal HP. No coins; berries 1 time in 2 (BALANCE).
- **Avoid the charge:** jump over him.

### 2.5 Phases
| Phase | HP left | Change |
|---|---|---|
| P1 | All to 2/3 | Slam and call |
| P2 | 2/3 to 1/3 | Faster, adds the charge |
| P3 | Last 1/3 | **He splits.** He shakes for 90 frames, then two halves hop 48 px apart |

The halves share one HP bar and pass through each other. In P3 an opening ends after 1 hit per player. With 2 or more
players alive, each half picks a different target.

### 2.6 Beaten
1. **Frame 0:** key awarded. Attacks and Goombas vanish in dust. Players can't be hurt.
2. **0-60:** both halves shrink to normal size.
3. **60-90:** they look at each other, turn, and run out through the exit.
4. **90-150:** the Root key floats down in the middle. Both gates open.

### 2.7 Notes
- **Tools:** a player with no gear can win by stomping. The copper sword does the same damage with less risk. A hammer
  hits him safely in Dizzy.
- **More players:** the halves split the party's attention.
- **Death:** §1.3. The lantern is one door away, so a retry starts within 10 seconds.
- **Reused:** the Goomba picture, small Goombas. **New:** everything else. This is the framework's test.
- **Aim:** a new player wins within 2-4 tries.

### 2.8 Acceptance for ticket 085
- A scripted player wins with stomps only. Every state is reached and logged with its frame.
- Unit tests: leap height and length, wave reach, Goomba spots, the HP thirds, the split.
- Self-check and online 8/9 through a win and a wipe: 0 mismatches, 0 diverged.

## 3. Boss 2: Iggy
He built a tilting stage to show off and never thought about which side he was standing on.

**Arena:** the stock Iggy room **[Stock]**: a tilting platform over lava, one screen.
```text
                  o  ball
      I
  ____________________
      \______________/        tilts slowly left and right
~~~~~~~~~~~~~~~~~~~~~~~~~~~  lava
```
- **Idea: no HP.** Hits push him down the slope. The bar shows how far he is from the edge.
- **He must go over the edge twice.** The first time he grabs the rim and climbs back, angrier.
- **Phases:** before and after that climb. The wait before a throw drops from 128 frames **[Stock]** to 72.

| Attack | Warning | Avoid |
|---|---|---|
| Ball **H**, rolls at 1 px | 87 frames of wind-up **[Stock]** | Jump it, or stand uphill |
| Touching him | He walks slowly | Come from above |

- **Tools:** a stomp pushes for 24 frames, a fireball for 16 **[Stock]**. Sword, hammer, boomerang and bomb also push for
  16. The push goes downhill, so timing beats gear.
- **Players:** a stomp pushes 24, 20, 18 or 16 frames with 1-4 players; other hits 16, 13, 12, 11.
- **Player death:** §1.3. Falling in the lava costs HP and returns you to the high side.
- **Reused:** platform, movement, ball, fall. **New:** pushes for tools, the climb, edge bar, ending.
- **BALANCE:** use its damage and its 84-second target. Its HP (48) isn't used.

## 4. Boss 3: Morton
He walks up the wall, over the ceiling, and drops on whoever he finds below.

**Arena:** the stock hall, one screen, closed by two pillars **[Stock]**.
```text
|   <-- M -->            |   ceiling
|                        |
|M           v           |   drops when he is over you
|________________________|
```
- **Phases:** thirds of his HP. He walks at 1 px, and 1.5 px in the last third **[Stock]**.

| Attack | Warning | Avoid |
|---|---|---|
| Drop **H**: when a player is within 16 px of being below **[Stock]** | New: he stops and shakes for 30 frames | Step aside |
| Landing: stuns players on the ground for 40 frames **[Stock]** | The fall itself | Be in the air as he lands |
| Touching him on a wall | He is easy to see | Keep off the walls |

- **Opening:** after a landing. The stock pause is 40 frames; make it 70 so that two hits fit.
- **Tools:** thrown tools reach him on the ceiling, at half damage.
- **Players:** he drops on the nearest player below him. A player who isn't stunned can cover one who is.
- **Player death:** §1.3.
- **Reused:** walking, drop, shake, pillars. **New:** warning, longer pause, HP, ending.

## 5. Boss 4: Lemmy
A show with three Lemmys, and only one of them is real.

**Arena:** the stock pipe room **[Stock]**: seven pipes at different heights over a floor, one screen.
```text
          ||        L?        ||
   L? ||      ||          ||      || L?
 ______________________________________
```
- **Idea:** the real one and two dummies come out of random pipes. Hit the real one.
- **Cycle [Stock]:** 48 frames hidden, 64-80 rising, 64 out, 36 going down.
- **Opening:** while he is out. **One hit per player:** he ducks 24 frames after the first. Two rounds take about 440
  frames, which fits BALANCE's 9 seconds for two hits with a little time for wrong guesses.
- **Phases:** each third of HP adds one loose fireball (0, 1, 2).

| Attack | Warning | Avoid |
|---|---|---|
| Fireball **H**, bounces | Enters slowly from the side, 48 frames | Jump it |
| Rising into a player | The pipe shakes for 24 frames (new) | Don't stand on pipes |
| Hitting a dummy | It squeaks | The real one ducks at once |

- **Tell (new):** the real one moves as soon as he is out. Dummies hold their pose for 16 frames.
- **Tools:** a boomerang can check two pipes in one throw. A frost bomb holds the pipes near it still for a round.
- **Players:** one more dummy for 3-4 players. The stock code puts dummies in slots 0 and 1 **[Stock]**, so this needs
  work.
- **Player death:** §1.3.
- **Reused:** pipes, cycle, defeat. **New:** tell, fireball phases, HP. **The first arena to build.**

## 6. Boss 5: Ludwig
The serious one. He conducts the fight in three movements: fire, spin, leap.

**Arena:** the stock wide hall, two screens **[Stock]**.
```text
|                                              |
|  L  ))) o   o   o                            |
|______________________________________________|
```
| Movement | Frames | Warning | Avoid |
|---|---|---|---|
| Fire: 4 fireballs, one per 64 frames, 2 px **[Stock]** | 255 | He leans back; 48 frames before the first | Jump between them |
| Spin **H**: slides in his shell, up to 3 px **[Stock]** | ≤ 255 | Pulls in his head for 30 frames (new) | Jump over; he turns slowly |
| Leap **H**: a high arc **[Stock]** | About 100 | Stops and crouches for 48 frames **[Stock]** | Run under |

- **Opening:** the Fire movement. In his shell he can't be hurt. One round is about 610 frames, BALANCE's 10 seconds.
- **Phases:** first third as above. Second: every third fireball moves at 1 px, so the gaps change. Last: he follows a
  leap with another spin.
- **Tools:** a fireball or cape spin cancels one of his fireballs (new).
- **Players:** he fires at one player and spins at the next.
- **Player death:** §1.3.
- **Reused:** all three movements. **New:** order changes, spin warning, HP.

## 7. Boss 6: Roy
Morton's trick, by someone who has practiced. The room gets smaller each time you hurt him.

**Arena:** Morton's hall. **After each third of HP, both walls move in by 16 px [Stock].**
- **Phases:** 1: as Morton, at 1 px. 2: narrower, and he feints. 3: narrower again, 1.5 px, two drops in a row and the
  wall kick.

| Attack | Warning | Avoid |
|---|---|---|
| Drop **H** and landing stun | 24 frames, with a growl | As Morton |
| Feint (phase 2): stops and shakes, then walks on | The same shake, no growl | Listen |
| Wall kick **H** (phase 3): crosses the room at 2.25 px, 3 tiles up | He crouches on the wall for 30 frames | Stay on the floor |

- **Opening:** 70 frames after a landing; after a double drop, only the second.
- **Tools:** he can't leave his route, so bombs under his path pay off.
- **Players:** four players in the last, narrow phase is crowded. That is meant.
- **Player death:** §1.3. The walls reset.
- **Reused:** Morton's movement, moving walls. **New:** feint, double drop, wall kick, HP.

## 8. Boss 7: Wendy
Pipes again, but the floor is lava, and it breathes.

**Arena:** the stock Wendy room **[Stock]**: pipes of equal height. New: lava with narrow ledges between the pipes.
```text
   ||  W?  ||      ||  W?  ||      ||  W?  ||
 __||______||__  __||______||__  __||______||__
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~  rises and falls
```
- **Cycle and opening:** as Lemmy, with 48 frames out.
- **Phases:** 1: the lava is still. 2: every 600 frames it covers the ledges for 120; players stand on pipes. 3: every
  420 frames, with two fireballs in the room.

| Attack | Warning | Avoid |
|---|---|---|
| Lava tide | 90 frames of bubbles and a rising tone | Climb onto a pipe that isn't shaking |
| Ring **H** (new, phase 2 on): rolls along the ledges at 1.5 px | She holds it up for 40 frames | Jump |
| Rising into a player | The pipe shakes for 20 frames | Change pipe |
| Fireball **H** | As Lemmy | |

- **Tell:** her bow moves on the real one. Dummies hold still for 12 frames.
- **Tools:** fireballs do half damage to her. The ice flower is the best power-up. A frost charm halves lava falls.
- **Players:** one more dummy for 3-4 players, as Lemmy.
- **Player death:** §1.3. When beaten she sinks into the lava **[Stock]** and shouts from off screen that she is fine.
- **Reused:** pipes, cycle, sinking. **New:** tide, ledges, ring, HP.

## 9. The gate: Larry
The youngest got the job nobody wanted: hold the drawbridge. He takes it very seriously.

**Arena:** Iggy's room, dressed as a drawbridge on two chains. The fight stands between the seven keys and the castle.
Winning is saved, so it is fought once.
- **Idea:** push him off, as with Iggy. No HP. **He must go over three times.**
- **Phases:**
  1. Tilt and balls, as Iggy, with a throw every 96 frames of waiting.
  2. He climbs back up a chain. The bridge tilts further and he throws two balls, 30 frames apart.
  3. One chain breaks. The bridge leans to his side for 240 frames, then swings. He also stomps.

| Attack | Warning | Avoid |
|---|---|---|
| Ball **H** | 87 frames of wind-up | Jump |
| Double ball **H** | He holds up two | Jump, wait, jump |
| Stomp: tilts the bridge at once | Jumps on the spot, 30 frames | Move uphill before he lands |

- **Tools, players, player death:** as Iggy. The lantern is outside the gate.
- **Reused:** Iggy's room and code: the original uses the same code for both **[Stock]**. **New:** climbing, chain, stomp.
- **BALANCE:** use its damage and its 132-second target. Its HP (208) isn't used.

## 10. Bowser
He holds the heart of the world and won't give it back. The fight is the stock roof battle, with your friends in it.

**Arena:** the stock castle roof, one screen **[Stock]**.
```text
            .-------.
            | Bowser|   flying car
            '-------'
   k                        k      wind-up Koopas
 ______________________________________
```
**The rule of the fight [Stock]:** only a stunned Mechakoopa thrown at him does damage. Two hits end each phase. Keep it:
it is what makes this fight different from the eight before.

| Phase | What he does [Stock] | Warning | Avoid |
|---|---|---|---|
| 1 | Swings over the roof, up to 3.5 px, and drops two Mechakoopas | The car opens for 127 frames | Stay out from under it |
| Between | Flies off. Flames fall, one per 32 frames **H** | 128 frames, the music changes | Read the gap and move with it |
| 2 | Follows you at up to 2 px. Drops a steel ball **H** twice for each pair of Mechakoopas | The car turns over for 127 frames | Run past, then jump the rolling ball |
| Between | Flames again | | |
| 3 | Bounces across the roof with the car **H**. Mechakoopas go on | Each bounce shakes the screen | Run under while he is up |

**Open-world changes**
- **Weapons** stun Mechakoopas: stomp, sword, thrown tools, bombs. On the car they clang and do nothing. No gear can skip
  this fight, and none is required. Gear still helps with armor, food and stunning.
- **Damage:** a thrown Mechakoopa takes 1/6 of the bar with 1-2 players and 1/9 with 3-4. BALANCE's 320 HP can't work
  here,
  because its 40 hits would need 40 Mechakoopas.
- **Carrying:** Use picks up a stunned Mechakoopa; Break throws it, upward while aiming up. **CONTROLS.md has no way to
  carry things, so ticket 145 must add this.** Big Boo needs it too.
- **Friends:** where the stock car throws a mushroom between phases, a village friend throws you food from the roof door
  instead. A best friend throws a power-up. They can't be hurt there. With no friend, the guide does it.
- **The princess isn't in this story.** Skip her sprite and her picture in the car.
- **Players:** with 3-4 players the next pair of Mechakoopas comes after 60 frames, and each phase takes 3 hits.
- **Bar:** 6 or 9 marks.
- **Player death:** §1.3, back to the lantern below the roof. A wipe restarts at phase 1. On Easy, from the third wipe on,
  it restarts at the last phase reached.
- **Ending:** the car fails and spins away **[Stock]**. Stop before player state 11 and play SCRIPT §9.
- **Reused:** the whole battle. **New:** friends, carrying, damage, ending.
- **Left out:** a fight on foot. The original has no pictures for it.

**Rematch:** after the ending he is back on the roof every 7 in-game days, with a faster phase 3, for materials
(BALANCE decides which). The world stays saved.

## 11. Mini-bosses
All use §1. They have 1-2 phases and one trick each. HP is half that of the main boss of the same tier (BALANCE), unless a
fixed number of hits is given. A wipe leads back to the house's lantern. More players: HP and minions only.

### 11.1 Koopa captain (lookout, side stronghold; tier 1-3)
A veteran with a shield, who fights in formation even when alone.
```text
|      ___        ___     |
|  C            g   g     |
|_________________________|   24 x 8, two ledges 3 up
```
| Attack | Warning | Avoid |
|---|---|---|
| Shield: blocks hits from the front | Always up while he walks | Hit from behind or above; the boomerang's way back works |
| Shell rush **H**: 2.5 px, bounces off 2 walls | 40 frames, he pulls in | Jump. Then he is dizzy for 80 frames: **the opening** |
| Horn (below half HP): two green Koopas | 45 frames | A hit from behind stops it |

**Reused:** Koopa pictures at 2 × 2. **New:** shield, rush, horn.

### 11.2 Underwater swarm (wreck; tier 3-4)
Not one enemy but a school that moves like one. It parts around you and closes behind.
```text
~~~~~~~~~~~~~~~~~~~~~~~~~~~~
|   ><> ><>        []      |
|  ><> ><> ><>        []   |   26 x 10, two pillars, air at the top
|__________________________|
```
- **Body:** 12 fish in one record. One fish leaves for each 1/12 of the HP lost, so the school itself is the bar.

| Attack | Warning | Avoid |
|---|---|---|
| Ring: closes around a player | Circles for 90 frames | Swim out through the gap |
| Lance **H**: crosses at 2.5 px | Forms a line, 45 frames | Hide behind a pillar. It scatters there for 80 frames: **the opening** |
| Two rings (below half) | As the ring | |

**Reused:** fish pictures. **New:** the school. **Needs swimming (144).** Without it, use the captain here.

### 11.3 Cloud guy (cloud nest; tier 4)
A smug weather-maker who can't stand it when someone else has nice weather.
```text
     (C)~~>
  ___      ___      ___
       ___      ___          26 x 12, five clouds, a soft floor that returns you
```
| Attack | Warning | Avoid |
|---|---|---|
| Spiny rain, 3 eggs per pass | 30 frames each | Move on; Spinies stay on the clouds |
| Gust: pushes players at 1 px for 90 frames | Puffs up, 45 frames | Stand at the windward edge |
| Lightning **H** (below half) | A dark cloud marks a platform for 60 frames | Leave that platform |

**Opening:** after three passes he swoops low to laugh, for 90 frames. **Reused:** the cloud rider and Spinies; test
them in
the window first. **New:** gust, lightning. **Extra reward:** his cloud, for one ride.

### 11.4 Big Boo (ghost house; tier 5)
Too shy to be looked at, too proud to leave. **Uses the stock room.**
```text
|   #    ( B )    #   |
|  ###           ###  |
|_____________________|   blocks to throw lie on both sides
```
- **Stock cycle:** invisible for 192 frames, still for 80, fades in, then floats visibly. Only a **thrown block**
  hurts him,
  three times **[Stock]**. Those 3 hits replace BALANCE's HP.
- **Attack:** floats through you **(H)**. **Warning:** the fade-in, about 48 frames. **Avoid:** stand where he isn't
  looking.
- **Open world:** tools and fire pass through him. A worn ghost lamp keeps him visible for 120 frames longer.
- **More players:** two more blocks to throw per player, 3 hits still.

### 11.5 Reznor (Bowser's castle, room 8; tier 7)
Four guards on a wheel, over a bridge that doesn't last. **Uses the stock room.**
```text
        [R]
    [R]  +  [R]      wheel: one turn in 512 frames
        [R]
 =====================  bridge
```
- **Fire H:** each lifts its head for 32 frames, then fires at the nearest player, at least 256 frames apart **[Stock]**.
- **Hurt them** by hitting their platform from below **[Stock]**: one hit each, 4 in all, instead of BALANCE's HP. A
  sword or
  hammer swung upward at the platform counts too.
- **Half-way:** after two are gone, the bridge breaks, one pair of tiles every 64 frames **[Stock]**. Then stand on
  the empty
  platforms.
- **More players:** the bridge breaks half as fast with 3-4.

### 11.6 Raid captain
Leads a night raid. No arena: it is fought in the village street, between houses you care about.

| Keys | Captain | Raiders (BIOME_SHEETS, Kingdom) |
|---|---|---|
| 0-1 | Green Koopa with 3 extra HP **[Fact]** | Goombas, green Koopas |
| 2-3 | Chargin' Chuck, 10 + 3 + 3 × keys HP. Carries a banner | Adds red Koopas and Rexes |
| 4-5 | The same, with a horn: 2 more raiders, at most twice | Adds Spinies and Bob-ombs |
| 6-7 | The same, and he charges walls: breaks placed blocks on his way | Adds Chucks |

- **Charge H:** warning 45 frames, 2.25 px, up to 10 tiles. **Opening:** 70 frames after he hits a wall.
- **Banner:** while it stands, raiders within 8 tiles break blocks a third faster. It falls when he is below half HP.
- **When he is beaten,** each other raider runs away with a chance of 1 in 2 (hash of the night and member).
- **More players:** one more raider for each player beyond the first, within the 12 sprite slots.
- **Player death:** STORY §4b. The raid goes on. Villagers can fight him and can die.
- **Reused:** the stock Chuck. **New:** banner, horn.

## 12. Tickets
| Ticket | Work |
|---|---|
| 084a | `OwBoss`, state tables, hits and openings, HP bar, gate, wipe, key and reward award, story save bits |
| 085 | Bramblebrow in stronghold 1 |
| 084b | Arena zones: enter, leave, stock endings caught, rollback and online tests |
| 084c | Pipe room with Lemmy; HP in stock rooms |
| 084d | Tilting platform with Iggy |
| 084e | Halls with Morton and Ludwig |
| 087 | Roy and Wendy on top of 084c and 084e |
| 088 | Captain, swarm, cloud guy, Big Boo; carrying |
| 089 | Larry, Reznor, Bowser, ending |
| New, raids | Raid captain by keys |
