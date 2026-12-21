# Character customization (owner, 2026-12-21)

Players can change how Mario and the other characters look:
- **accessories:** hats, glasses, backpacks and similar;
- **colours;**
- **later, original reworks** of the characters, if the game moves away from the SMW sprite art.

## Where the sprites are (private)

There is a local export at `/Users/bigman/Github/smw-characters/`. It is **ROM-derived and never committed.** Its
README says how to rebuild it and how an agent should work with it. It holds:
- contact sheets of all 70 poses for each power-up (small, super, cape and fire) and each character (Mario and
  Luigi);
- every pose as an indexed PNG;
- the raw player graphics bank (GFX32);
- `poses.json`, which maps each pose to its pieces, tiles and palettes.

The export tool itself contains no ROM data.

## How a player is drawn (constraints)

The engine side is `src/smw_rtl.c`, `SmwCoopTileGfx`.
- **Pieces.** A pose is 2-6 sprite pieces.
  - The head and body are 16×16 tiles from the character's GFX32 bank, chosen per pose.
  - A few pieces are shared tiles from the common sprite graphics, such as the cape's small parts and held items.
- **Colours.** There are 15 colours: 5 fixed for everyone and 10 of the character's own, with a second set of 10 for
  fire.
- **Existing mechanism.** `coop_characters.dat` replaces the GFX32 tiles and colours 6-15 for Toad and Toadette.
  Original or free-licensed outfits and reworks can ship the same way.

## Plan

| Step | What | Notes |
|---|---|---|
| C1 | Custom colours per player (colours 6-15, normal and fire) | Already planned in PLAN §2.8b ("8 players and custom colors"); saved per player, sent when joining online |
| C2 | Accessory overlay layer | Per-pose overlay pixels drawn over the player after its pieces, using its palette. The overlay is chosen per player and synced online as an ID. Render only: nothing in the rollback hash beyond the chosen ID. Needs an overlay format (per pose, 64×64, anchor at 24,8) and a budget check for extra sprite pieces per player |
| C3 | Accessory art | Original art drawn over the exported poses as a size reference, never traced. Starter set: 4 hats, 2 glasses, 1 backpack. Requested through the art-request format (TILESET_PIPELINE §9) |
| C4 | Customization screen | A page in the L+R menu: colours, accessory, character |
| C5 | Original character rework (optional) | Redraw every pose from scratch at the same sizes and anchors, shipped as a character `.dat` like `coop_characters.dat`. The owner reviews provenance first |

Open questions: CH1 and CH2 in [QUESTIONS.md](QUESTIONS.md).
