# 086a — Stronghold 2, Spore keep: rooms 1-7

Phase: 7 · Depends on: 085 · Branch: ow/086a-spore-keep (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 2-4, 6 and 7 (Stronghold 2), [BIOME_SHEETS.md](../BIOME_SHEETS.md) (mushroom
grotto), [SCRIPT.md](../SCRIPT.md).

## Steps
1. New parts: bounce cap (with and without a channel) and sprung block, in the room file syntax, the checker and the game.
2. Draw rooms 1-7 in `assets/forts/2-spore-keep.txt`, using the checker. Room 1 must teach the short and the held bounce.
3. Placement in a mushroom grotto, with its own entrance and look, clear of stronghold 1, villages and existing shafts.
4. Room 7 ends at a gate that stays shut. Iggy (084d), the vault and his reward come later; leave one marked call site.
5. The guide points here only once the gate leads somewhere, so not yet. The entry banner works.

## Acceptance
- [ ] A script plays rooms 1-7 alone, 0 stuck; frames of every room viewed. Two players online: 0 diverged. Self-check: 0.
- [ ] Every new part can be reset by leaving the room; nobody can be shut in. Tested alone and with a partner.
- [ ] Stronghold 1 still plays through with script 43. Worlds from version 21 load; tested on a copy with edits there.
