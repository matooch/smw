# 233 — Quests: talking about them

Part of: 203 · Agent: Sonnet · Branch: ow/233-quest-talk · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_dialogue.h, src/ow_dialogue.c, tests/ow_dialogue_test.c, src/ow_folk_game.c, src/ow_mode.c, src/ow_hud.c, src/ow_save.c

## Facts
`OwFolkTalk` in src/ow_folk_game.c starts a talk, `OwTalkAdvance` turns the page: greeting, second page, then what the villager does (kOwTradeLine, kOwUpgradeLine, kOwLiveLine, kOwFortLine). Line numbers are saved: add
new ones only at the end, before kOwLineEnd, and raise the limit in src/ow_save.c (`int last = in[5] >= ...`) with a new version.

## Steps
1. New lines, short, in the voice of docs/open-world/SCRIPT.md: the wish (two variants), progress, "that is what I needed", thanks (two), and "come back when you have it".
2. When the greeting is over and `OwTrust` for this player is 0: instead of the trade, the villager says the wish, with the quest's text (`OwQuestText`) on its own line, and the quest is taken (`OwQuestTake`). If all four
   entries are full: say so.
3. Talking again: the progress "GOOMBAS 4/10". With tier 1 to 3 the villager first offers their trade as before, and mentions the next wish on the page before it.
4. Fulfilled: for things to bring, the player is asked "GIVE 10 WOOD?" with yes and no, in the way the bed question or the invitation asks. Yes takes them (`OwInvRemove`). Then: tier + 1, thanks, a sound,
   `OwFolkWarm(f, player, 12)`, the quest is dropped, and what is open now ("I WILL TRADE WITH YOU NOW").
5. A villager who is hostile, asleep, hurt or in a raid talks as now, without quests.

## Accept
- [ ] Unit tests for the new pages of the talk.
- [ ] A run in a new world (`SMW_OW_RULES=1`): talk to the trader, wish; talk again, progress; `give` the things; talk, yes; trade opens. Pictures of each step.
- [ ] A world with rules 0: the trader trades at once, as before. Self-check.
