# 111 — Village NPCs: non-violent townsfolk that wander and go home at night

Phase: villages · Depends on: 110, 117 · Branch: ow/111-npc-actor (from ow/int-1221b) · Status: todo · Owner: Codex

## Goal
Read `docs/open-world/VILLAGES.md` §2 (NPCs) and the defaults in `QUESTIONS.md` V1: original designs, not Nintendo
characters.
- Each village (110) has 2-5 townsfolk who wander inside the village bounds by day, go into their house at dusk
  (`OwIsNight` / `OwDayPhase`) and come out at dawn.
- They never hurt players, and players can't hurt them.
- This ticket covers the NPC actor only. Dialogue (112), trading (113) and raids (115) come later. Leave a role field
  (trader, smith, guide, innkeeper) and a "talk" hook.

## Spec
1. **State.**
   - The NPC state for villages near players lives in `g_ow` or in the zone state (decide, following 117), so it is
     saved and hashed and is deterministic.
   - Integer only. Each NPC has an id derived from (seed, village left, index), a role, a home house, a position and
     a simple state machine (idle, walk, go home, inside).
   - Distant villages keep no per-frame state. When a village comes into a zone's window, its NPCs are placed
     deterministically from the clock (by day they spread out, by night they're home).
2. **Drawing.** Each NPC is drawn as an original sprite, a simple 16×24 townsfolk figure with 2 walk frames.
   - Make the pixel art in code or as an original PNG under `assets/` that the build packs.
   - Follow the `coop_characters.dat` overlay path (see CHARACTERS.md) or draw through the extra-actor path the
     co-op players use (`SmwCoopDrawExtraPlayer` in `src/smw_rtl.c`), whichever fits.
   - Give each role a palette tint.
   - Never use ROM-derived art in a committed file.
3. **Interaction.** Players pass through NPCs with no collision damage either way. Enemies ignore them (until 115).
4. **Debug.** `SMW_OW_FINDVILLAGE=1` (110) starts you at a village.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. A pure unit test covers the NPC placement and state machine
      across day and night.
- [ ] Frames are viewed (never committed):
  - by day, NPCs walking in a village;
  - at night (`SMW_OW_CLOCK=25000`), the streets empty;
  - at dawn, NPCs out again.
- [ ] Self-check walk through a village by day and across dusk: 0 mismatches. Online 8/9 at a village: 0
      "diverged".
