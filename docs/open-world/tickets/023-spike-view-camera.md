# 023 — Spike: a camera per player online

Phase: 2 · Depends on: Phase 1 · Branch: ow/023-spike-view-camera · Status: todo

## Goal
A note that answers: can each online player see a view centred on themselves while the simulation keeps one shared
camera? What would it cost, and in which steps?

## Context
- PLAN 2.3, owner decision 2026-12-19.
- Questions the note must answer, with file:line:
  1. What in the simulation depends on the camera? Sprite spawn from the level list, despawn off-screen, tilemap
     streaming to VRAM, OAM placement in sprite draw code, layer 2, HDMA, and anything else.
  2. Can the PPU render the same frame twice with a different scroll? (`ppu.c`: is the render a pure function of
     VRAM, OAM, CGRAM and the registers?) If so, does the needed VRAM exist? Only about 64 columns around the
     simulation camera are uploaded.
  3. Option A: render-only, by re-rendering with patched scroll registers plus extra VRAM. Option B: a second PPU
     state per view, fed by a port-side tile upload from the level table, with sprite OAM re-projected. Option C:
     separate simulation cameras per player, plus code that keeps everything alive near any player. Give the
     rollback and determinism impact of each.
  4. A recommendation and a ticket breakdown.
- A small experiment is welcome, kept on the spike branch: render a second view offset by +128 px and dump it with
  `SMW_SHOT`.

## Files
- create: `docs/open-world/spikes/S4-view-camera.md`; experiments only on the branch

## Acceptance
- [ ] The note answers 1–4.
- [ ] Any experiment PNGs are referenced in the report.

## Out of scope
Building it.

## Review (Claude, 2026-12-19)
A Sonnet subagent wrote the note on `ow/023-spike-view-camera` (88f3b62: `spikes/S4-view-camera.md`). The
experiment is in 530350e: a `SMW_VIEWDX` re-render, which stays on the branch and is not merged.
Verdict: **accept the note.**

Recommendation: option A+.
- One shared simulation camera.
- A render-only view pass per client on a scratch PPU. Layer 1 is already drawn from the level table in co-op rooms,
  so VRAM is not a limit.
- The "near the camera" alive/cull/OAM tests become "near any player's view".

I looked at the experiment PNG: the terrain shifts exactly 128 px, and the sprites don't re-project, as the note
says.

The largest piece is the sprite and player re-projection, ticket 5 of the note's breakdown. A leash of about 384 px
is the fallback.

Build tickets are to be cut after 021 lands, since re-base changes the same positions.
