# 232 — Quests: what you do counts

Part of: 203 · Agent: Sonnet · Branch: ow/232-quest-count · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_enemy.c, src/ow_mode.c, src/ow_quest.*, src/ow_folk_game.c

## Facts
`RewardKill(player slot, k)` in src/ow_enemy.c runs once for each enemy that a player kills with a tool, stomp or throw. `spr_spriteid[k]` is its sprite.

## Steps
1. After `OwClaimReward` succeeded in RewardKill, count the kill for every player whose slot is in this zone and who has a matching quest (`OwQuestDefeat`). Slot is not player: `OwZonePlayer`.
2. Are there kills that never come through RewardKill (a shell that hits another enemy, fire, a star, bombs)? Find them. Where one can say which player did it, count it; else leave it and write it in the report.
3. Ghost houses and keys aren't counted: they are read from the story when needed. `OwQuestHave(q, story, inventory, entry, player)`: keys `popcount(g_ow.story.keys[player])`, houses whose reward this player took or
   that are cleared (`OwStoryBossBeaten(kOwHouse + i)`), items `OwInvCount`.
4. When a defeat quest becomes complete: a sound for that player's machine only as other notices do it, and the notice "10 GOOMBAS DONE" with the villager's name through the same way as other notices in
   src/ow_hud.c.

## Accept
- [ ] A run with `SMW_OW_LOG=1`: take a quest with a debug line in the console or a script, defeat Goombas (spawn them with the console), log "ow quest p0 goomba 3/10".
- [ ] Two players in one zone, both with the quest: one kill counts for both. Self-check.
