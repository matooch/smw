# 199 — Start with less health and earn more

Phase: balance · Depends on: 196 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md)

**Owner:** "Should start with less health, and gain it either by crafting a special advancement, or finding resources in dungeons."

## Do
- Health is 2 HP a heart; kOwMaxHp = 20 (10 hearts) becomes the ceiling, and each player gets their own maximum. A new player starts with **5
  hearts** (10 HP). Players in worlds saved before this keep 10.
- **Life heart**, a new item: used from the belt it adds one heart for good and fills all hearts, with a sound and a flash of the row.
  At 10 it is not spent.
- **Found:** one for each player in the reward of each ghost house and of strongholds 1-7 (first time only, like the other rewards).
  Tell the player what it is.
- **Crafted:** at the anvil, from materials of the first two ores plus something from enemies; only up to 7 hearts, so the rest come from
  dungeons. Above that the recipe says "ONLY DUNGEONS HOLD MORE".
- Everything that fills or compares with kOwMaxHp (src/ow_hp.c, ow_farm.c, ow_arena.c, ow_hud.c, ow_save.c, sleep, OwLastLight, main.c) uses
  the player's maximum. The HUD shows empty hearts up to the maximum only.
- Look at docs/open-world/BALANCE.md: with 5 hearts an ordinary hit (4 HP) leaves three hits to live. Keep first-day enemies fair, and
  note every number you change there under your report's Decisions.
- Original icon art for the item.

## Accept
- Unit tests: maximum, cap, crafting limit, old save keeps 10 hearts, new player 5.
- Runs: craft one, use one, a ghost-house reward for two players. Pictures of the hearts row at 5, 7 and 10.
- Self-check and online pair.
