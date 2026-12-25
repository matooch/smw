# 219 — Life hearts in ghost houses and strongholds

Part of: 199 · Agent: Sonnet · Branch: ow/219-life-heart-found · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_fort_game.c, src/ow_hud.c

## Facts
`TakeReward(slot, player, number)` in src/ow_fort_game.c gives a player the boss's reward, once each: `g_ow.story.rewards[player]` holds a bit per house or stronghold.

## Steps
1. For numbers 1-7 and the houses (`OwIsHouse(number)`), the same chest also gives one life heart, in the same step as the reward: both or neither. Check that there is room for both before
   anything is added; if not, nothing is taken and the chest stays closed for this player, as it does now when the pack is full.
2. The notice that shows the reward (`seen[player].gift` in src/ow_hud.c) names both, for example "HEAVY BOOTS + LIFE HEART". It must fit in a quarter pane.
3. Players who already took a reward in an old world get nothing new; they have 10 hearts.

## Accept
- [ ] A run of a ghost house from start to reward: `SMW_OW_SCRIPT=218 SMW_OW_FINDFORT=9` (debug-switches.md), with the log and a picture of the notice. And script 219 with a partner: both get one.
- [ ] A full pack: nothing is lost.
- [ ] Self-check with script 218.
