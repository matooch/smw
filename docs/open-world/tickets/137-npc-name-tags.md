# 137 — NPC name tags

Phase: villages · Depends on: 111 · Branch: ow/137-npc-name-tags (from ow/int-1222) · Status: done · Owner: Qwen

## Goal
When a player is within 3 tiles of a townsfolk NPC, show a small name tag above the NPC's head with their name and
role, e.g. "PIP · TRADER". That way players know who to talk to.

## Today
- NPCs are in `src/ow_npc.h` / `ow_npc.c` (`OwNpc`: id, role, position). They're drawn in `src/smw_rtl.c` (search
  `npc`).
- The HUD's small text drawing is in `src/ow_hud.c`. The dialogue box (112, `src/ow_dialogue.c` or `ow_hud.c`) draws
  text with a font: reuse it.

## Steps
1. **Names.** Pick from a fixed table of 32 short **original** names (max 6 letters, e.g. PIP, MOSS, TANSY, BRAM,
   OLIVE, RUFUS). Never use Nintendo character names. The name is `names[npc id % 32]`, deterministic.
2. **Role words.** TRADER, SMITH, GUIDE, INNKEEPER. Use the role names that 111/112 already define.
3. **Drawing.** For the local player only (each zone or machine draws its own), for each NPC within 3 tiles
   horizontally and 2 vertically: draw the tag centered above the NPC's head, in the HUD/overlay pass (after the
   world, before the HUD). Use a dark box with light text.
4. **Render only.** No simulation state changes, and nothing in the snapshot or the hash.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] A frame at a village (`SMW_OW_FINDVILLAGE=1`, seed 1234) shows a tag above the NPC next to Mario. Viewed,
      never committed.
- [ ] Self-check walk at a village: 0 mismatches.

## Done and review (Qwen via the runner, Claude review, 2026-12-22)
`ow_hud.c` and `ow_hud.h`, render only. **Accept.**
- **My frame** (seed 1234 at a village): "MAPLE - SMITH" above the smith next to Mario.
- Merged into `ow/int-1222`. Walk self-check: 0 mismatches. Installed.
