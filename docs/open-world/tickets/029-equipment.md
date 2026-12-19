# 029 — Power-ups as equipment, saved with HP

Phase: 3 · Depends on: 027 · Branch: ow/029-equipment · Status: todo

## Goal
Power-ups are items. Each player has one equip slot; their SMW power-up comes from it every frame, so hits never take
it away and Y does what the power-up does (fireballs, cape spin) for free. HP and the equip slot are in the save file.

## Context
- SMW power-up byte: `player_current_power_up` (g_ram 0x19): 0 small, 1 big, 2 cape, 3 fire. It is per player
  context; set it for the loaded player.
- `OwPlayerInput(p)` (`src/ow_mode.c`) runs once per frame per player with that player loaded, inside the simulation.
- Inventory: `src/ow_inv.h` (`OwInv`, raw uint8 fields, saved and hashed as bytes). Item ids today are `OwTile` ids
  1-3 (`src/ow_world.h`). Placing is in `src/ow_edit.c` and uses `OwInvSelectedItem`.
- The HUD icon for an item: `Icon()` in `src/ow_hud.c`.
- Save file: `src/ow_save.c/.h` (pure, version 1, `tests/ow_save_test.c`) and the glue `src/ow_saveio.c`, which copies
  between `g_ow` and `OwSaveData`. The online start packet carries the same bytes (coop.c `QueueStart`), so no
  protocol change is needed beyond the file format.

## Files
- edit: `src/ow_inv.h/.c`, `src/ow_mode.c`, `src/ow_edit.c` (refuse to place non-block items, one line),
  `src/ow_hud.c` (`Icon` only), `src/ow_save.h/.c`, `src/ow_saveio.c`, `tests/ow_inv_test.c`, `tests/ow_save_test.c`
- do not touch: everything else

## Spec
- Items: `enum { kOwItemMushroom = 16, kOwItemCape, kOwItemFlower };` in `ow_inv.h`, with
  `uint8_t OwItemPowerUp(uint8_t item)` → 1 / 2 / 3, else 0, and `bool OwItemIsBlock(uint8_t item)` (1..kOwTileCount-1).
  Power-up items stack to 1 (OwInvAdd must not stack them).
- `OwInv` gets `uint8_t equip;` (item id, 0 = none) at the end.
- `OwPlayerInput(p)`: when `g_ow.active` and `player_current_state == 0`, set
  `player_current_power_up = OwItemPowerUp(g_ow.inv[p].equip)`.
- `SMW_OW_GIVE=1` additionally puts one mushroom, cape and flower in bag slots 8, 9, 10, and `SMW_OW_EQUIP=N` (debug)
  sets every player's equip to item N at boot.
- `Icon`: original simple pictures from `Fill` (mushroom: red cap/white stalk; cape: yellow; flower: orange) — no ROM art.
- Save version 2: after each player's `selected` add `equip` u8 and `hp` u8. `OwSaveParse` still reads version 1 (equip 0,
  hp full). `ow_saveio.c` copies both ways.

## Acceptance
- [ ] No warnings, `make test` passes: power-up items do not stack; `OwItemPowerUp` table; a v2 round trip keeps equip
      and hp; a v1 file (written by the test by hand) parses with hp 20 and equip 0.
- [ ] `SMW_OW_EQUIP=18 SMW_OW_HURT_EVERY=200 SMW_OW_LOG=1 SMW_SHOT=900:/private/tmp/ow029.bmp:quit ./smw --open-world 1234`:
      the log shows hits, and the frame shows fire Mario (convert to PNG, list the path).
- [ ] Save/load: run with `SMW_OW_EQUIP=17 SMW_OW_SAVE_SECS=10 SMW_DATA_DIR=/private/tmp/ow029d` for 20 s (assets
      symlinked into that folder), kill it, run again without `SMW_OW_EQUIP`; with `SMW_OW_LOG` print the loaded
      equip and hp — equip 17.
- [ ] `SMW_OW_SELFCHECK=1 SMW_OW_EQUIP=17`: only "ok" lines.

## Out of scope
Equipping from the screen (030), picking power-ups up from the world, armor items, crafting.

## Review (Claude, 2026-12-19)
Qwen (4 commits to 2b427bd). Verdict: **accept with fix.** Power-up items 16-18, equip slot in OwInv (saved and hashed), the power-up set from it every frame while the player state is 0, blocks-only placing, save version 2 (equip + hp, v1 still loads), kOwSaveMax updated. PNG viewed: fire Mario. Fix (mine, d70aaea on ow/030-equip-slot-ui): co-op protocol 17, since the open-world state and the start packet's save changed.
