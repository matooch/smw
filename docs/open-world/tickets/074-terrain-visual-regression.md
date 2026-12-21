# 074 — Visual regression against the reference explorer

Phase: 9 · Depends on: 070 · Branch: ow/074-terrain-visual-regression · Status: todo · Owner: Sonnet

## Goal
A headless check that renders a world area through the game's terrain path and compares it with the explorer's
render of the same `sample.bin` coordinates.

## Spec
- A debug mode, `SMW_OW_TERRAIN_DUMP=x,y,w,h`, writes the terrain layer only (no sprites, HUD or sky) for those
  world cells to a PNG in `/private/tmp`.
- A Python script compares it with a reference PNG exported from the explorer (export by hand, kept locally). It
  reports the share of pixels that differ and fails above a set threshold: 0 for structural, and a tolerance chosen
  for blending.

## Acceptance
- [ ] Passes for 3 areas on structural-only rendering. The threshold and areas are written in the ticket report.
