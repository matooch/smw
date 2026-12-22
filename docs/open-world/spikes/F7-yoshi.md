# F7 • Yoshi in the open world (163)

**Use stock riding and simple pen animals (B).** One stock mount per rider already works in one zone.
The dangerous operation is copying a zone. One animal became two ridden animals, and in a separate
test two animals became one runaway after reunion. Both errors replay deterministically. Sprite slots
cannot identify a permanent animal.

## Repeat locally

Use a fresh disposable save per run. **Scene 1 writes water and lava into the world.** Move any real
save aside first. With the normal assets installed, run from the worktree root after `make -j8`.
This example captures two riders. Use the same switch on all peers. Leave it unset for normal play.

```sh
T=/private/tmp/ow163-spike-yoshi
mkdir -p "$T/zone2"
sed 's/DisableFrameDelay = 0/DisableFrameDelay = 1/;s/#OutputMethod = SDL/OutputMethod = SDL-Software/' smw.ini > "$T/fast.ini"
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy SMW_OW_LOG=1 SMW_OW_SELFCHECK=1 \
  SMW_OW_SPAWN=0 SMW_OW_YOSHI=2 SMW_SHOT_EVERY=15:$T/zone2 \
  SMW_SHOT=1400:$T/zone2/end.bmp:quit ./smw --config "$T/fast.ini" --open-world 1 \
  --simultaneous-coop 2 > "$T/zone2.log" 2>&1 &
pid=$!
wait "$pid"
sips -s format png "$T/zone2/frame_000645.bmp" --out "$T/zone2/frame_000645.png"
```

Local evidence uses `$T/<run>.log` and `$T/<run>/frame_NNNNNN.png` (six digits).
Only the text belongs in git. Frame numbers below refer to samples before the game step.
Capture every 5 for one, 15 for co-op, 45 for crowds and 600 for dry.
Omit the co-op argument for solo. Seed 1, no manual input. Samples repeat on replay.

| Run | Switch | Players | Stop | Successful self-checks |
|---|---|---:|---:|---:|
| one | 1 | 1 | 800 | 2 |
| dry | run | 1 | 4200 | 11 |
| n2, n4, n8 | 2, 4, 8 | 1 | 810 | 2 each |
| zonerun, zone2 | run, 2 | 2 | 1400 | 3 each |
| four | 4 | 4 | 750 | 2 |
| off | unset, also omit SPAWN and set SMW_OW_WALK=1 | 1 | 4200 | 11 |

Zero mismatches in all runs. The switch caches only the scenario. It uses the simulated frame
counter and existing player, sprite and edit state. Frame 312 spawns through stock status 1 inside
the first replay. The zone2 replay ending at 720 crosses the split. Self-check samples 60-frame
intervals. It does not cover every transition or simulate a network connection.

## What happened

- **Mount and feed.** Drop the player onto sprite 35 hex. In one at 335, `ride=1 slot+1=8`.
  Power at 375 extends the tongue (390, `mouth=1`). Frame 395 shows a Goomba on it,
  `mouth=2 prey=6`. At 420, `coins=1` and `mouth=0 prey=255`. The enemy was swallowed.
- **Liquids and dismount.** Flood the rider at 440 and replace the water at 510. See one 465
  (`hp=20 swim=1`), 535 (`hp=17 swim=1`) and 585 (`hp=14`), all riding. Lava hurts the player.
  No separate animal HP or permanent death was observed. Spin at 585 gives `ride=0 slot+1=0`
  by 590 while slot 7 stays live in state 0. At 605 Mario is visible alone. A live slot does
  not guarantee a visible loose animal. This tests immersion, not swimming a full lake.
- **Run, jump and rebase.** Dry 630 has `vx=36 vy=-75 p0=2340,188 ride=1`. At 650 Y is 132.
  At 2280 and 2400 the window moves from (-128,97) to (0,105), player X from 6032 to 4253
  (world X 3984 to 4253), still riding slot 7. See dry 3600.
- **Crowds.** At 405 in n2/n4/n8 there are 2/4/8 live animals. In each, slot 7 is stuck at
  (2304,202) in ridden state 1 while the player reports `ride=0`. The final slot+1 is 7/5/1.
  The pictures show one low animal, one farther right, then none. Each Spr035_Yoshi writes
  sprites_yoshi_slot_index. ProcessNormalSprites hands the previous value to
  yoshi_stray_yoshi_flag. PlayerGFXRt_01EA70 positions and draws just that one. In simultaneous
  co-op SmwCoopBeginSprite's targeting logic in smw_rtl.c skips loose animals without a free owner.
- **Two riders.** Zone2 395 has two mouths retracting and two distinct owners (8 and 7).
  See 390 and the simultaneous jump at 645. Split at 656 copies both slots into both zones.
  At 660 player 0 now points to 7, at 670 has lost the ride and both animals there are in panic
  state 2. See 675. At 840 player 1 still rides slot 6. Merge at 846 retains the destination
  sprites. At 850 both ride flags are zero and only runaway slot 7 remains. See 870.
- **One animal, two zones.** Zonerun 650 shows only player 0 riding. Split at 659. At 670
  both zones have slot 7 in state 1, at X 2177 and 2452, attached to different players.
  OwZones Split copies the sprite pool and Merge transfers player images without importing
  their sprites. These are ownership failures even with matching hashes.

## State audit

From variables.h, kCtxRanges in smw_players.c and the sprite 35 routines in smw_01.c.
These are the named Yoshi globals, including adjacent stock systems so they can be excluded
from the animal record.

- Already switched per player — player_riding_yoshi_flag, sprites_yoshi_slot_index,
  yoshi_stray_yoshi_flag, yoshi_current_yoshi_color, yoshi_carry_over_levels_flag,
  yoshi_in_pipe, flag_display_yoshis_wings, yoshi_yoshi_has_wings, yoshi_stomp_ground_flag,
  yoshi_key_in_mouth_flag, timer_yoshi_tongue_is_out, timer_yoshi_tongue_init,
  timer_yoshi_squatting, yoshi_swallow_timer, yoshi_walking_frames, yoshi_xpos, yoshi_ypos,
  yoshi_berry_being_eaten, yoshi_laid_egg_contents, yoshi_ducking_flag, yoshi_egg_lay_timer.
  The pose offset player_relative_yposition_during_screen_shake is switched too.
- Shared in a zone — growing_yoshi_timer, flag_yoshi_saved, in_yoshi_wings_bonus_area,
  counter_eaten_red_berries, counter_eaten_pink_berries, counter_pink_berry_cloud_coins.
  Growth also writes flag_sprites_locked and player_freeze_player_flag. The sprite resets
  unusedram_7e191b. Collision uses sprites_second_tracked_sprite_index as scratch.
- Stock progression and scenes — players_has_yoshi (indexed), flag_prevent_yoshi_carry_over,
  flag_disable_no_yoshi_intro, flag_override_no_yoshi_intro_for_midway_entrance,
  timer_no_yoshi_intro_door_timer, sprites_draw_ending_yoshis. Collectibles use
  counter_yoshi_coins_collected, counter_yoshi_coins_to_display and flag_collected5_yoshi_coins.
- Per sprite, spr_table00c2 holds the riding state, spr_table1594 the mouth phase,
  spr_table151c the tongue length and spr_table160e the prey slot. Preserve or clear references
  together. Co-op adds g_yoshi_thanked, had_yoshi, yoshi_color and in_mouth in the existing
  rollback machinery. None supplies a persistent animal ID.

## Pictures

PlayerState00_00CD8F selects poses 0x20, 0x21, 0x27, 0x28 and duck 29 decimal.
PlayerDraw composes the rider and a separate mount. Spr035_Yoshi_HandleOffYoshi selects
head/body frames, using graphics_dynamic_sprite_pointers_top_lo and bottom_lo at offsets 6 and 8.
Extra players capture their own OAM entries and dynamic pointers. SmwCoopTileGfx resolves
GFX32 through the player's character, with stock tiles for missing replacements. Luigi uses
the stock layout and a different palette. The loader overlays Toad and Toadette tiles and
recolors Toad for yellow. Four 400 reports four mounted slots (8,7,6,5). Four 645 shows
blue Toad, Mario, Luigi and yellow Toad jumping. The HUD overlaps the riders at 360.
Toadette was checked by data, not played. Comparing the first two RAM pointers of each small
pose in assets/coop_characters_poses.txt minus 0x2000 against the offsets in both installed
character records gave five of five head/body pairs for each (`poses.log`, e.g.
`Toadette 39 ['own', 'own']`). No new combined rider sheets are needed for these poses.

## Choice and implementation order

| Approach | Work and risk | Player impact |
|---|---|---|
| A. Stock per player throughout | Moderate for one companion each. High for pens because every loose animal needs independent update, drawing and sprite capacity. Same zone transfer risk as B. | Keeps stock roaming and contact. A one-per-player limit hides extra animals at home, as in n8. |
| B. Stock while ridden, simple animals elsewhere | Moderate. Reuse tested physics and poses. Handle zone transfer and dismount explicitly. | Six visible pen animals need no normal sprite slots. Loose animals lose stock tongue and collision behavior. Panic and rescue need simple world rules. |
| C. New mount simulation and drawing | Highest effort. Replace movement, collisions, prey, abilities, animation and co-op integration. Easier identity control, highest feel and parity risk. | Can keep individual behavior everywhere but loses stock riding feel, shell powers and tongue interactions until rebuilt. |

1. Give each animal a stable ID and one authoritative record shared across zones. Save, snapshot
   and hash owner, home, name, color, seeded trait, growth, hunger, HP, location and life state.
   Keep drawings out of it. Make death terminal and test save/reload.
2. Implement egg, baby, feeding and pen capacity up to six. Draw from records. Refuse hungry
   mounts and limit each owner to one outing. Resolve competing claims in stable player order.
3. Bind a stock slot on mount. On dismount or injury transfer back to the same ID with world
   position and rescue timer. Define lava damage and low-HP flight separately from player HP.
4. On split retain the sprite only with its rider. On merge reserve a destination slot, translate
   coordinates and remap both owner indices. Resolve prey first. If full, return the animal to
   the world record once. Never infer death from a missing sprite.
5. Replay split, merge, rescue and death with ID uniqueness assertions, full slots and simultaneous
   tongues. Then test real peers with delayed inputs and reload a saved pen after a death.
