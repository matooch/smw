# 112 — Talking to NPCs: text box and line tables

Phase: villages · Depends on: 111 · Branch: ow/112-npc-dialogue (from ow/111-npc-actor) · Status: done · Owner: Codex

## Goal
`VILLAGES.md` §2 "Dialogue": walk up to a townsfolk NPC and press Up to talk. A text box shows lines from a small
table. The line depends on the NPC's role (trader, smith, guide, innkeeper), the time of day, and a simple
per-village counter of talks.

## Spec
1. **Input.** Press Up next to an NPC: within 1 tile, facing it or not. Use 111's talk hook.
   - Talking is simulation state: who is talking to whom and the line index, in `g_ow`, saved and hashed, so it is
     deterministic online. The text box drawing is render only.
   - While talking, that player is frozen in place. A or B advances or closes the box.
   - Other players are not affected. Each player has their own conversation.
2. **Lines.**
   - Use original text: 4-6 short lines per role (max 2 rows of about 28 characters), plus 1-2 night lines ("It's
     late, come back in the morning") and a guide hint that points to the nearest minion boss direction. STORY.md
     has no boss positions yet, so use a placeholder line.
   - Write them in a C table (`src/ow_dialogue.c`).
   - Pick the line from (NPC id, talk count, `OwIsNight`): deterministic, no RNG state.
3. **Text box.**
   - A bordered box at the top or bottom of the screen in the HUD layer, drawn like the other HUD overlays
     (`src/ow_hud.c`, `ow_inv_ui`).
   - Use the existing HUD font if there is one; otherwise make a small original 8×8 font in code.
   - Never use ROM art in committed files.
   - Each zone shows only its local player's box (117).
4. **Hook for 113.** For a trader, the last line offers "Trade?". Confirming calls a stub
   `OwTradeOpen(player, npc)` that does nothing yet.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. Add a test for line selection.
- [ ] A scripted talk with `SMW_OW_FINDVILLAGE=1` (add an `SMW_OW_SCRIPT` value if needed) shows the box with a
      line. Frames by day and at night are viewed and listed, never committed.
- [ ] Self-check during a conversation: 0 mismatches. Online 8/9 with the **same** env on both machines: 0
      "diverged" by frame 3,600.

## Done (Codex, 2026-12-21)
Committed by Claude from Codex's uncommitted work:
- a9ffd62: line tables and line choice, with a test.
- 433f737: talking in the game: per-player conversation state (saved, hashed, per zone), the player frozen while
  talking (a guard in `smw_00.c`, CRLF kept), the text box, the `Trade?` stub, and script 17.

## Review (Claude, 2026-12-21)
**Accept.**
- **Codex's checks:**
  - 31 test programs pass.
  - Script 17 talks, advances to "Trade?" and closes, by day and at night.
  - Self-check during a conversation: 0 mismatches.
- **My checks:**
  - I viewed the trade frame: the "P1 Trade? A/B" box at the top and the NPC beside Mario.
  - Online 8/9 at a village (same env on both machines) to frame 3,600: 0 divergences.
