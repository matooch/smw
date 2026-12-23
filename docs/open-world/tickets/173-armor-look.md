# 173 — Helm and vest on the player

Phase: art · Depends on: 151 · Branch: ow/173-armor-look · Status: accepted, merged · Owner: Claude

The refitted look from [151](151-armor-mockup.md), approved by the owner 2026-12-23. `src/ow_armor.c` recolors the hat and shirt
pixels of the player's own graphics (pure, `tests/ow_armor_test.c`); `src/smw_rtl.c` lays it over the native and the extra players.
Drawing only: protocol and world file are unchanged. Debug: `SMW_OW_ARMOR=n`, player p wears metal n + p.
