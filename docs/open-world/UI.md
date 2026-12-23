<!-- Ticket 157, Codex. Picture links are local, in /private/tmp/ow157-ui-design-pass/ (never committed). Since then Y runs, X opens the bag, and inventory and crafting are tabs (owner, 2026-12-22); those win over the tables below. -->

**Decided 2026-12-23: the owner picked A**, with B's list for recipes. Built by tickets 158a to 158c.
# Field kit · UI design review 157

**Choose A, the horizontal belt and spatial pack.** Slot 3 stays slot 3 when the bag opens. Eight direct selections, all 32 locations and all five wearables share one mental model. B gives the selected item more room and keeps the lower edge clear but takes away the leading edge of a jump, and sorting moves the target of a swap. Keep B's category list for recipes.

Review [the alternatives](v3/pack.png) first. Top row A then B, second row their packs, last row allowed and blocked aim. Then [four at 720p](v3/coop720.png), [events](v3/events.png), [craft and commerce](v3/market.png), [all recipes](v3/recipes.png), [village](v3/village.png), [start](v3/start.png), [system](v3/system.png), [detail and TV](v3/detail.png), [secondary actions](v3/actions.png), [mouse controls](v3/mouse.png). Read pairs left to right. Native panels are 320×180. Inspect with nearest-neighbour scaling. These are static proposals. No game or save changes.

## Decisions for the owner

1. Approve A for play and inventory, with B's list for browsing?
2. Approve separate player views for couch play? This requires camera work. Use corner drawers until then.
3. Should solo pause only on Esc, as drawn, or also on opening the pack?
4. Approve automatic menu collapse under threat, retaining the last safe focus?
5. Approve the working title Super Mario Biome for this pass?

## Current renderer audit

Each link is a native-size sheet. Folder with the same basename has individually named PNGs and a log. The second number is requested zoom, the last is player count.

| View | Solo | Four local |
|---|---|---|
| Original 256×224, 4:3 presentation, 100 | [1](audit-0-100-1.png) | [4](audit-0-100-4.png) |
| Original 50 | [1](audit-0-50-1.png) | [4](audit-0-50-4.png) |
| Wide 398×224, 100 | [1](audit-1-100-1.png) | [4](audit-1-100-4.png) |
| Wide 50 requested, 67 actual | [1](audit-1-50-1.png) | [4](audit-1-50-4.png) |

The last case cannot reach 50 in this build. SmwOwZoomMinPct rounds 39800/600 up. Do not mark native wide 50 verified. Dimensions above are the framebuffer before display stretching. No ultrawide requested.

Seed 1, FINDVILLAGE and GIVE, external test harness, SDL dummy video/software, terrain pack present. A single settled frame feeds the real overlay functions. The harness stages isolated UI states, including maximum wallet, tools, stock views, chest, talks, menu tabs, solid contrast swatches and swing. It does not navigate there with controllers. Setup uses campaign title VRAM, a cleared backdrop, and the real setup renderer in each width/count. Setup ignores world zoom so its two zoom samples are identical. Four bars use four local slots, one inventory open. The zone filter shows local talk/shop only. [Forced shared chest](shared/chest.png) exercises the alternative with zones off. No inference of simultaneous bag support from a staged shot.

| Picture | Observation and action |
|---|---|
| [Field](audit-0-100-1/field.png) · [four](audit-0-100-4/field.png) | The same D1 appears four times with no player number on the bars. Rows consume roughly y130–220. Hearts compete with dirt, coins are backed well. Move vitals to a labelled top strip. |
| [Snow](audit-0-100-1/snow.png) · [sky](audit-0-100-1/sky.png) · [lava](audit-0-100-1/lava.png) | Red hearts survive snow better than orange lava. Sun washes out on snow. The dark name plate survives all three. Plates under every glyph and heart, including the day icon. These are controlled flat fields, not visits to three biomes. |
| [Aim](audit-0-100-1/aim.png) · [four zoomed](audit-1-50-4/aim.png) | The blade crosses the body. The red outline on red soil loses meaning at low zoom and can fall behind the second HUD row. Preserve the tool pivot, add an X and reserve the target bounds. |
| [Bag](audit-0-100-1/bag.png) · [craft](audit-0-50-4/craft.png) | White title crosses cloud. Coordinates run into player HUDs. Tiny ingredient pictures have no names. Gold outlines carry focus by themselves. One long list and no station jump. Move debug coordinates off play screens. |
| [Chest](shared/chest.png) · [trade](audit-0-100-4/buy.png) · [sell](audit-0-100-1/sell.png) · [smith](audit-1-50-4/smith.png) | Four lists leave one visible row each. Even one list hides the actor. Buy and sell look alike. Smith crams cost and output together. Give each user an explicit mode, selected offer and separate receipt. |
| [Talk](audit-0-50-4/talk.png) · [tag and banner](audit-1-50-1/field.png) | Dialogue covers the welcome banner and uses A/B even on PC. Overlapping villagers share a narrow label area. Current BRAM and REEDBROOK fit. No reproducible clipped NPC name here. Show one nearest speaker and queue the banner. |
| [Display](audit-0-100-1/display.png) · [input](audit-0-100-1/input.png) · [play](audit-0-100-1/play.png) · [online](audit-0-100-1/online.png) · [about](audit-0-100-1/about.png) | Almost full frame, tightly spaced tiny lines, SNES labels instead of actions, low-emphasis selected row. A long address or save path needs a scrollable field. Replace tabs with action groups and context help. |
| [Count](audit-0-100-1/count.png) · [party](audit-1-50-4/party.png) · [join](audit-0-100-1/join.png) | Five choices in a shallow strip, blinking cursor, no device ownership or reason for a long search. Use visible device rows, persistent pointer and cancel/retry. |

### Two revisions

- [First pack](v1/pack.png) and [first village](v1/village.png) had weak row focus, tiny subjects and relationship hearts crossing P1. [Second](v2/pack.png) doubles non-stack icons, adds a gold row with ink pointer and a slot notch, and moves hearts left. Check [v2 village](v2/village.png).
- V2 left day and currency as similar numeric pills, two highlighted columns in B, and an ambiguous map without a keyed legend. [Final](v3/village.png) keys the map and isolates the blocked mark. V3 spells DAY, adds coin and pack/craft buttons, separates selected damage from the goal and gives the active tab a rule. In B, change focus between panes with left/right. The retained category stays gold while only the focused pane has a pointer. See additional TV and local proofs in detail and coop720.

## Drawing contract

- Draw UI after world zoom/tint, before final presentation. One virtual 320×180 surface per view. At 1280×720 use 4× solo, 2× in 640×360 quarters. Two users take opposite halves with a centred logical surface, three use four cells with spare view for shared status. For a 960×720 original-aspect viewport use 3× solo, or reflow quarter views to 240×180 at 2×. Keep world behind unused space. Snap to whole pixels.
- Compact 240-wide version uses x8..231. Header stacks wallet below day, belt stays 175 wide, secondary actions move to a menu. Stack panes on separate pages. Six rows, single column, 32 characters per row. Gear gets its own tab. Protect an extra 5% inset in TV mode.
- Ink #211928, plum #392839, rim #754352. Milk #fff2d6 primary, mint #87e6bf prompts, gold #ffcc6b active, rose #ff957e danger, fog #d7bdba unavailable. Never type on the rim or scenery. Measured on plum in order 12.32, 9.18, 9.18, 6.41, 7.73 to one. Ink on gold 11.42. Selection includes shape. Disabled rows retain readable text with X and a reason, inspectable but inert.
- Main plate (22,9) 276×162, stepped 2 px corners, 1 ink then 1 rim, 11 px side inset, short high-left gold stitch. Header y18, separators y30/147, content y36..141, prompts y155. Tabs underline active label. Rows/buttons 254×16 on 18 pitch. Split list 121 wide, detail 129, gap 4. A 6-row page shows position and wraps by page. Hover and focus share one chevron and inverse fill. Press sinks 1 px, returns on release.
- Belt x72 y150, eight 21×21 slots with 1 gap. Four rows in pack at x33 y36. Icon 14×14 alone, 7×7 over a separate two-digit count for stacks. Worn cells 73×15, five rows. Focus uses gold edge and raised notch. Locked story keys are separate. Hearts 7×7 on 9 pitch, 2 HP each, split left for half, outline only when empty. Resource bar 6 high, inset 1, phase ticks cross it, always pair with numbers.
- Original capitals 5×7, advance 6, line pitch 11. Title 2× or 3×. TV doubles advance and height, 22 pitch, reflows to 22 characters per line (16 in compact), paginates at word boundaries, groups actions in More. Show a long seed alone across two lines if needed. No scaling down or clipping. Normal 720p cap heights 28 solo / 14 four, TV 56 / 28. See detail lower left. Physical TV and overscan still need a couch check.
- Tooltip follows focus after 15 frames, immediate on Details. Opaque 118×65 up to 17 glyphs per line, above or beside focus, flip then clamp to own bounds. Longer reasons go to details. Keep player, attack, cursor and selection clear.
- Sounds proposed by name, original recordings pending. Tick moves, Fold opens, Tuck closes, Clink transfers, Bell confirms, Knock refuses, Alarm warns. Suppress repeat ticks within 5 frames. Open in 6 frames from 3 px below, close in 4, item lift 2 px. Reduced motion snaps. Damage uses a 6-frame rim pulse, reduced uses a stationary broken heart for 30 frames. No white screen flash.

### Width checks

- Name 12 including SILVER SWORD, 2 spaces and 2 digits fit 16 cells (95 px) in a 121 px row after the 17 px pointer inset. Split details permit 19, single rows 39, header 38. Dialogue reserves two full 28-character lines (167 px each) plus its own name and action rows. WILLOWHOLLOW and 12+3+9 speaker/role fit. Do not insert long names into fixed headers alongside a wallet. Put balance on a separate line when over 38.
- Coin uint32 4294967295, day 119305 at 36000 frames/day, seed uint64 18446744073709551615, stack 99, planned price 975, purse 380. Reserve five digits per unit, seven total for 65535 × 99. Use full numbers in receipts. Handle counts above 99 across stacks, maximum combined inventory 3168 in four cells. Show 999+ only on optional distance badges, exact distance on map. Validate generated strings before display. Long device names and paths scroll by caret with full text on detail.
- All 83 recipe outputs are rendered in recipes.png. Details take one line per input, maximum three. Distinguish the two PLANK results by count and ingredient. Group counts Hand 10, Bench 26, Furnace 7, Anvil 28, Cook pot 6, Charm table 6. All visible even when missing a station. Six tiles is in range. A missing station blocks Make only.

## Interaction

Last deliberate action controls prompts per player. Ignore stick drift and stationary mouse. Mouse motion over 3 px, a click, keydown or pad edge switches prompts without firing the focused command. Keyboard and mouse share one local seat. Other local players use assigned pads.

| Intent | Mouse only | Keyboard only | Controller only |
|---|---|---|---|
| Focus / accept / back | Hover, click, visible Back or right click off slots | Arrows or WASD, Enter or Space, Esc | Stick or D-pad, A, B |
| Tabs / page | Click tab, wheel, page arrows | Tab and reverse, PgUp/Dn | LB/RB, triggers |
| Bag / craft / map / pause | Pack, Craft, click day for Map, P badge for Menu | E, C, M, Esc | Y, X, D-right, Menu |
| Choose slot / aim | Click or wheel, pointer | 1–8, arrow reticle | LB/RB, right stick |
| Hit / use / talk | Left / right | J / K proposed | RT / LT |
| Split / quick / details | Right click / Quick button / hover | X / Q in bag / I | X / Y / R3 |
| Text | Click field then key grid | Type and edit directly | A on key grid |

Every action prompt is clickable including Close and More. Give icon-only buttons a text tooltip. UI captures pointer until release. Suppress gameplay edges on transitions. World controls otherwise follow CONTROLS.md, including Shift only for run, F power, Q drop outside inventory, Z zoom. For full mouse-only play expose a toggle from the P badge with held movement arrows, run toggle, jump, spin, power, drop and zoom buttons. Latch direction with a second click to release, clear on menu/focus loss. Map cannot capture a play click. Provide a palette for punctuation and host addresses. Cancel capture with an on-screen cross or long B/Esc, allowing short B/Esc to be rebound.

Drag from occupied slot past 3 px, release to merge up to item cap or swap. Click then click, or two accepts, performs the identical operation. Keep overflow at source. Split starts at floor half, arrows adjust 1..n-1, One and Half presets. Confirm picks up the amount. Quick sends to opposite chest/bag or bag/belt, partial stacks first then first empty by index. Equipment only accepts its kind. Back, tab switch, interruption or invalid destination returns the stack to source. Revalidate source and room before atomic commit. Never discard an item on close.

Press counts below are from code paths, not timed user trials. One down/up or drag counts once. Start closed, first row and slot 1, in range, enough materials. Page changes preserve focus per station.

| Task | Today | Proposed |
|---|---|---|
| Open bag / craft | E or C, Y or X, 1 | 1 each, mouse also 1 |
| Craft bench | C, confirm = 2 | 2 in Hand |
| Craft torch from bench | C, up wraps, confirm = 3 | C, down, confirm = 3 |
| Move slot 1 to 9 and close | E, pick, down, place, E = 5 | 5 manual, E quick Esc = 3 with empty bag, mouse open drag close = 3 |
| Split half into next slot | Unavailable | Open, split, confirm, right, place = 5 |
| Take first chest stack | Use, confirm = 2 | Use, Quick = 2 |
| Buy first item or upgrade first tool | Use, greeting, offer, confirm = 4 | Use, Trade or Smith on greeting, confirm = 3 |
| Select slot 8 from 1 | 1 by number or LB | 1, also clickable |
| Reach next six recipes | 6 downs when available | 1 page |
| Open map / choose goal | Unavailable | M = 1 / E, goal shortcut, pin first = 3 |

## Screen behaviour and required data

Use the navigation table everywhere. Each row below names its sheet, local action, data and missing feature. Values like stock quantities, pen HP, raid duration and names are examples pending gameplay decisions.

| Sheet / screen | Layout, action and source |
|---|---|
| Pack / field | HP and player number left, clock and wallet right, belt below. Use inventory selected, item/count, HP, coins and clock. Armour from helm, vest, power and buffs. Show breath only submerged, eating cooldown and named buff seconds from simulation timers. Needs equipment save, breath and F1/F5. |
| Pack / target | Draw tool at hand facing aim, swing from latched phase. Four corner ticks for break, plus for place, X blocked, mining bar under target. Reuse reach and sight result. Outline follows zoom, text does not. Replace sample glyphs with 147 icons later. |
| Pack / A and B | A navigates in 8 columns, shoulder to Gear, choose slot to inspect stats. B filters by category then selects ordered rows with original slot number. Pin from goal footer, open seven-key ledger with More. Needs 4 new gear slots, item effects and story target selection. |
| Events / boss | Above belt show name, phase thresholds and hp/max from 084. At lock freeze 60 frames, show name 90. Iggy and Larry use push counts, Bowser 6 or 9 hits, no HP. Keep warnings visible. |
| Events / raid | 180-frame village alert, then wave, remaining and time from raid state. Mark captain with label and offscreen arrow. Needs 139, captain entity and wave data. Replace shop actions with reason during closure. |
| Events / key and goal | Show awarded key and numbered seven silhouettes from shared bits, no pickup required. Under clock show changed goal 5 seconds and always in pack. Direction arrow optional. Select known fort, otherwise follow SCRIPT §2. Needs goal derivation and markers. |
| Events / entry | Use gate starts five seconds for everyone in fort. Lantern occupants enter, others can Watch. Countdown and roster from arena state, no local start timer. |
| Events / death | Show actual lost coins and contents. Easy or normal 0–1 keys 10%, normal 2–4 or Hard floor 25% plus bag, 5–7 50% plus belt too, worn gear stays. Return at bed/home or lantern. Mark every satchel separately for one day, outside arena gate when relevant. Needs death rules, owner, location and expiry. |
| Detail / dialogue | Nearest eligible tag above head, village on entry for 180 frames. Click or accept advances 2×28, choose role action on greeting, Back leaves. Existing NPC ID, role, town, dialogue and claim data. Script pages and per-player choices pending. |
| Market / crafting | Station tabs, six outputs and receipt. Select to make, Filter toggles ready, missing counts show X and exact shortage. Inputs, recipe ID, output space and live station mask required. Needs expanded recipes, placement and range. |
| Market / chest | Eight chest rows scroll beside 32 pack rows, swap active pane with tab. Transfer on Quick. Show free slots. Needs chest ID, ownership, contents and simultaneous transfer checks. |
| Market / shop | Buy or Sell list and receipt. Change quantity, display final integer quote, stock, personal purse and relationship tier. Reject excessive sales, no resident stacking. Needs R2, per-player dawn purse, stock and wider prices. Nova valuation belongs in details only. |
| Market / smith | Select carried tool by slot. Show next item, 3 bars, 20 × target tier coins, and refusal. Confirm replaces tool. Needs tier lookup for Nova, no armour upgrades. |
| Village / resident | Speaker and points, five hearts, two traits, likes, one job, daily request and invite threshold. Give from bag, confirm job with field/chest or guard duty, submit before dawn. Needs R1–4, R7/R9 and request bits. Hostility disables shops/jobs, expose fine. |
| Village / banner | Place outside claims, name, inspect resident, food, safety and house failures. Founder toggles builder access and invites. Needs valid houses, R5–6 and permissions. |
| Village / blueprint | Capture two corners up to 24×16, save, preview snapping, X blocked tiles, supply deficits and builder. Confirm only permitted cells, exclude protected/story blocks and contents. Needs R8–9. |
| Village / crops and pen | Select plot for age, water and compost, use held supplies. Choose one of six animals, feed, name, ride or inspect nest. Needs F2–8, growth timestamps, pen capacity, trait, food, HP and permanent death. |
| Village / map | Pan drag/arrows/stick, zoom wheel or page buttons, accept mark, select discovered star well then confirm travel. Need explored map, wells, eligibility, home, satchels and personal pins. Travel awaits rules. |
| Detail / looks | Live original stand-in, choose colour or badge, confirm per seat. Needs C1–4 cosmetic IDs, preview art and network support. No armour overlay assumed. |
| Start / worlds | Continue last world or open list from its card. Create edits name, uint64 seed, Easy/Normal/Hard. Preview penalty. Delete opens named confirmation, defaults Keep, require 2-second hold on Delete, cancel on release. Quit exits from title. Needs A1/A2 world index and save operations. |
| Start / setup and network | Assign 1–4 devices and looks. Host chooses save, capacity, villager damage and port. Join searches LAN or enters host/port. Use discovery, protocol and ownership. Needs standalone routing and host setting. |
| System / pause | Esc solo freezes with Resume/Settings/Save and quit. Online or local multiplayer menu remains live. Hold Home 3 seconds to leave arena, disconnect separately. Needs pause policy and arena command. |
| System / settings | Two pages, video, text, aim guidance, arrow, reduced flash, audio buses, motion and About with build/protocol. Preview changes, confirm, revert video in 10 seconds if untouched. Requires local preference storage. |
| System / rebind | Select device then action, record a fresh edge after release, show conflict and offer swap or cancel. Restore defaults per device. Include axes with dead zone. Needs I5 and action-based prompts. |
| System / connection | Roster with host and ready flags, leave, host starts when valid. Loss shows last world and cause. Retry discovery or edit address, return to title. Use lobby status, no promise of midgame reconnect. |

## Multiplayer and implementation order

1. Build font, measurement, plates, rows, focus, clipping, safe areas and device routing. Add automated width cases from verify.py. Maintain per-seat rectangles keyed by global player ID across zone remaps. Draw only local seats.
2. Implement belt, selector, tags and drawers. Clip all menus to their seat. In shared camera use assigned corner rectangles and the compact layout. Keep a protected rectangle around every living avatar, aimed tile, nearby attack and warning with 16 px margin. Try opposite edge inside seat, then compact, then collapse. Never move a panel into a neighbour's view.
3. Online and couch simulation continues. On incoming attack, damage, low air, lava or intersection with protected space, immediately hide obstructing UI, cancel drag, return controls and retain focus for manual reopen. Even vitals yield if unavoidable. One local pause must never stop others. Validate four simultaneous users before replacing today's single-open guard.
4. Implement inventory, transfer, dialogue, trade and recipe groups with current data first. Wire standalone title, local settings, binding and network status. Gate pending pages by the features above. Add story and combat feedback before towns, farming, map and cosmetics.
5. Keep hover, animation, presentation clocks, tooltips, layout and device hints outside g_ram, snapshots and hashes. Existing simulated inventory state stays authoritative. New gameplay operations require validated integer commands and protocol review. Recheck costs, range, owner, count and stock on the simulation tick in player order. Test contention, rollback, disconnect during drag and stale selections.
6. Re-run all views on hardware, verify couch distance, mouse-only, keys-only and pad-only tasks, overscan, large text, four menus during raids and rollback. These tests are future implementation gates.

## Reproduction and limits

Run python3 draw.py and python3 verify.py here with Pillow. Original glyphs, icons, scenery and stand-ins are in draw.py. recipes.txt is the local BALANCE §3 table extract. No game frame is input to the design generator. v1 and v2 are retained review snapshots. check.py adapts the repository's private tile-pattern check for final sheet cells and reflections. Flat fills and simple edge fragments are excluded, see check.log. This is a layout check, not production art clearance.

For audit only, collect.sh from the worktree after building uses the recorded build.log link line and temporary source copies. Then bash rerun.sh loads title glyphs, and python3 grid.py here assembles the sheets. Private captures, temporary executable and source copies stay here. No files to commit. Do not distribute the capture folder.
