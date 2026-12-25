# 235 — Quests: a list, and a mark over their heads

Part of: 203 · Agent: Sonnet · Branch: ow/235-quest-list · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_hud.c. Drawing only.

## Steps
1. On the map screen (`OwMapDraw`), a small panel lists the player's running quests, at most 4 lines: villager's name and `OwQuestShort`. Done ones in green with a tick. Without quests no panel. It must fit in a quarter
   pane; there it may be shown instead of the legend.
2. The village of each quest is marked on the map with a small flag.
3. Over a villager's head: a "!" in gold when the player's quest with them is fulfilled, a "?" in grey when they have a wish and the player hasn't talked with them yet (trust 0, no entry). See `Emote` and
   `OwNpcTagsDraw`: it must not cover a name tag or an emote.
4. Original pixel art, 8 x 8.

## Accept
- [ ] Pictures: the panel with 1 and 4 quests, a done one, both marks, and the same in a two-player split screen.
- [ ] A picture without quests is the same as before (`cmp`).
