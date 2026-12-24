# 193 — The caterpillar keeps together

Phase: fixes · Depends on: 192 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md)

**Owner:** "Caterpillar enemy glitches out. Appears on different y coordinates."

## Context
The Wiggler (sprite 0x86, `Spr086_Wiggler*` in src/smw_02.c:7444) draws its five segments from a history of low position bytes at
g_ram+0x19A7B. Two faults seen in the code:
1. `Spr086_Wiggler_Init_GetWigglerSegmentPosIndex` picks one of only four 128-byte histories with `k & 3`. The open world uses up to 12
   slots, so two Wigglers four slots apart write over each other.
2. When the window moves (src/ow_shift.c) sprite positions are shifted, but this history is not. Nothing there mentions it. Zones that
   split, merge or re-slot sprites may do the same.

Confirm each with a run before fixing. Also check that a segment never wraps around the screen (8-bit y) near the top and bottom.

## Do
- In the open world, no two live Wigglers share a history, and a history follows its sprite through window moves and slot changes.
  Prefer to choose the slot or to limit them to one per history when spawning over adding state, if that is smaller and complete.
- The original game's levels stay byte-identical.

## Accept
- A run with two or more Wigglers (SMW_OW_SPAWN=0x86,... or the console) while the window moves both ways: in every frame each segment is
  within 24 px of its neighbour. Log it from a debug check, before (fails) and after (passes).
- Self-check with 0 mismatches. Pictures looked at.
