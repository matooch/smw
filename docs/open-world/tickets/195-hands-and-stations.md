# 195 — Place from the hand, use the furnace, see what you made

Phase: feel · Depends on: 194 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md)

**Owner:** "Placing furnace is confusing. I should not have to place those items in a house. They should be placeable like any block." "If I
select item in my inventory, I should be able to place it from my hand, instead of needing to put it in a slot." "I want to interact with
the furnace, it should open the crafting menu for the furnace. I need some sort of verification that something was crafted. Text, sound."

## Do
1. **Stations are blocks.** Bench, furnace, anvil, pot and charm table place anywhere a dirt block does: open ground, a hill, a cave, on
   another block, with and without a house. Find what made it confusing by trying (OwPlace, OwPlaceSupported, OwPlaceTarget, BodyInTile,
   src/ow_edit.c) and fix that. On protected village land the refusal stays, with a short dull sound and the dim corners.
2. **From the pack to the hand.** In the pack, with a stack picked up or the cursor on an item, closing the pack (or a "hold" press shown in
   the hint row) leaves that item in the player's hand: it is selected, drawn in the belt's place for the held item, and places, eats,
   swings or throws like a belt item, though it stays in its bag slot. Choosing any belt slot puts it away. It never duplicates or loses
   items: when the stack runs out, or on death, drop, craft or trade, the hand falls back to the belt. Suggested: let `OwInv.selected`
   name any slot 0-31, and check every reader of `selected`.
3. **Use a station.** Y (or right click) at a placed station opens the pack on the crafting page at that station's recipes
   (`OwPackStation`), with its name as the title. It gets the badge of ticket 194. Village stations too.
4. **Confirmation.** Every craft: a sound (one for success, a dull one for refusal), the made item jumping out of the row with "+4 PLANK",
   and the new count in the pack. A refusal says why in the panel's message line: what is missing, which station, or no room.
   Drawing only; the count of crafts it reads may be state.

## Accept
- Unit tests for the held bag item: place to the last one, swap, drop, craft with it, death.
- Pad play: place a furnace on open ground from the bag, press Y at it, smelt a copper bar. Pictures of each step.
- Self-check with 0 mismatches, and an online pair where both craft.
