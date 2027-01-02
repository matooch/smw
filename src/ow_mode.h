#ifndef OW_MODE_H
#define OW_MODE_H

// Open-world mode (ticket 004). --open-world SEED stores the seed and boots straight
// into one fixed level, skipping title, file select, player select and the overworld
// map. See src/ow_mode.c and docs/open-world/spikes/S1-boot-into-level.md.
#include "ow_players.h"
#include <stdint.h>
#include "ow_flow.h"
#include "ow_chest.h"
#include "ow_nobuild.h"
#include "ow_fort.h"
#include <stdbool.h>
#include "ow_inv.h"
#include "ow_pack.h"
#include "ow_pad.h"
#include "ow_raid.h"
#include "ow_throw.h"
#include "ow_bomb.h"
#include "ow_dialogue.h"
#include "ow_village.h"
#include "ow_hp.h"
#include "ow_store.h"
#include "ow_refill.h"
#include "ow_farm.h"
#include "ow_satchel.h"
#include "ow_well.h"
#include "ow_town.h"
#include "ow_jobs.h"
#include "ow_quest.h"
#include "ow_map.h"
#include "ow_story.h"
#include "ow_boss.h"
#include "ow_yoshi.h"

typedef struct OwSwing {
  uint8_t item, left;  // Latch the starting tool through hotbar changes.
  uint16_t hits;  // One bit per normal sprite slot.
  uint8_t side;  // Toward the pointer: 1 left, 2 right. 0 follows the player's facing.
  uint8_t villager;  // Home + 1 of the villager this blow is meant for (ticket 160).
} OwSwing;

typedef struct OwCap { int32_t x, y; uint32_t until; } OwCap;  // World tile, and the clock when it is gone.
typedef struct OwJar { int32_t x, y, n; uint32_t until; } OwJar;  // A bridge of n cloud tiles from (x, y) to the right (ticket 086d).

enum { kOwCarrySlot = 15, kOwCarryThrow = 16, kOwCarryUp = 32, kOwCarryDrop = 64 };
// One player's open-world buttons this frame (ticket 145), from their OwPad.
typedef struct OwActs {
  OwPack pack;
  uint8_t held, press;  // kOwAct* buttons; press is the first frame.
  uint8_t used;         // Buttons a screen, a talk or a tool has taken: ignored until released.
  uint8_t aimed;        // kOwAim*.
  uint8_t bed_question; // Pending sleep confirmation, rechecked at the bed.
  int32_t use_x, use_y;  // World tile bound to the open station or sleep prompt.
  int32_t entry_x;
  int16_t entry_y;
  uint8_t room, fort;
  uint8_t drop_frames, drop_slot, drop_item;
  uint8_t carry;       // Sprite slot + 1 of what they hold in a boss room, and kOwCarry* in the frame they let go (ow_arena.c).
  int32_t wx, wy;       // World tile under the pointer, set before anything moves in the frame. Stepped: as OwAimStepped takes it.
  int32_t fall_from;    // Ticket 213: the world pixel row + 1 where the fast fall began, 0 when not falling.
  uint16_t breath, pad2;  // Ticket 266: frames with the head under water.
} OwActs;
// The target is the block in front, wx, wy or a controller's selector (ticket 192). Beds, chests and people are used
// by a pointer on them, or else from beside them.
enum { kOwAimFront, kOwAimPointer, kOwAimStepped };

// All open-world state outside g_ram. Saved with rollback states and co-op checkpoints
// (OwSaveLoad) and folded into the gameplay hash (OwHash), only while active. Later
// tickets add fields here. Fixed-size fields only; zero-initialised.
typedef struct OwState {
  uint64_t seed;
  uint8_t active;           // True once --open-world was parsed.
  uint8_t booted;           // OwBoot has run. In the snapshot so a rollback to before the boot re-runs it, matching g_ram.
  OwInv inv[kOwPlayers];             // Per-player inventory and L/R chord state (ticket 015).
  uint32_t coins[kOwPlayers];        // Balance follows the player in each live zone slot.
  OwHp hp[kOwPlayers];               // Per-player HP and armor (ticket 025). Filled by OwBoot; nothing calls it yet (026).
  uint16_t dig_cooldown[kOwPlayers];
  OwActs acts[kOwPlayers];
  OwSwing swing[kOwPlayers];
  OwThrows throws[kOwPlayers];
  OwBombRack bombs[kOwPlayers];
  int32_t mine_x[kOwPlayers];        // World column of the tile being mined (ticket 037).
  uint8_t mine_y[kOwPlayers];        // Row of the tile being mined (ticket 037).
  uint16_t mine_left[kOwPlayers];    // Frames left to mine it; 0 = not mining.
  uint16_t mine_total[kOwPlayers];   // Frames the mine started with (ticket 037): the progress bar's denominator.
  int32_t window_x0;        // First world column in the level table (ticket 020); any int32, a multiple of kOwRebaseCols (107).
  uint16_t window_y0;       // World row of the level table's row 0 (ticket 102): fixed after the boot until the vertical re-base (103).
  uint8_t respawn_who;      // Player + 1 whose respawn needs the window moved to the surface (ticket 103), done at the next frame start; 0 = none.
  uint16_t respawn_y0;      // The window_y0 to move to.
  uint16_t respawn_ypos;    // That player's ypos in the new window.
  int32_t spawn_x;          // World column of the start position (ticket 027); deaths respawn there.
  uint32_t clock;           // Day/night clock (ticket 049): simulated frames since boot; see src/ow_clock.h.
  OwDialogue dialogue;
  OwClaims claims;
  OwNoBuild no_build;
  OwChests chests;
  uint8_t sleeping[kOwPlayers];       // In a village bed at night (ticket 126), indexed like claims; wakes on any button.
  OwStory story;
  OwBoss bosses[kOwBossSlots];  // Fights (ticket 084). Shared by the zones: a room is wider than one. Never saved to disk.
  OwBeds beds;               // Per-player bed respawn point (ticket 133), set when sleeping, used when respawning without a claim.
  OwRaids raids;
  OwCap caps[kOwPlayers];            // Each global player's bounce cap (ticket 084d). Never saved to disk: it lasts 10 seconds.
  OwJar jars[kOwPlayers];            // Each global player's cloud bridge, kept like the caps.
  OwForts forts;            // Stronghold rooms, keys and lanterns (ticket 082).
  OwSatchels satchels;
  OwFarm farm;
  OwMap map;
  OwWells wells;
  OwTowns towns;  // Ticket 190: founded by players. g_ow.town is where everyone near is.
  OwJobs jobs;    // Ticket 191: what the people of players' towns work at,
  OwPlans plans;  // and the blueprints and sites.
  OwFlow flow;  // Ticket 227: water on its way into what was opened.
  uint8_t rules2;  // Ground choice (v74).
  uint8_t rules;  // Ticket 229: what the world was made with, see OwWorldSetRules.
  uint8_t pvp;    // Ticket 260: players hurt each other.
  uint8_t look[kOwPlayers];  // Ticket 264: what each player chose, see ow_look.h. Their machine says it again when they come back.
  uint8_t extra[kOwPlayers];  // Accessory ID, like look, independent of world saves.
  uint16_t emote[kOwPlayers];  // Ticket 274: what each player shows over their head, see ow_emote.h.
  OwQuestLog quests;  // Ticket 231.
  OwSettle settle;    // Ticket 237. All zero: everybody is there.
  uint8_t lesson[kOwPlayers];  // Ticket 268, see ow_lesson.h.
  OwWellMenu well_menu[kOwPlayers];
  OwRefill refill;          // Coin block hits awaiting the once-per-day refill (ticket 127); see src/ow_refill.h.
  OwFolks folks;            // Villagers who were met, hurt or killed, and how each village sees each player (ticket 160).
  OwYoshis yoshis;          // Every Yoshi: eggs, babies, the grown and the dead (ticket 171a). Shared by the zones.
  OwRaider raider[12];
  int32_t raid_left;
  OwTown town;              // Residents of the village intersecting this zone.
  uint32_t spawns;          // Enemies spawned so far (ticket 050); in the snapshot and the hash, so a rollback rewinds it.
  uint16_t spr_paid;       // One reward per spawn, retained through shell and carry states.
  uint16_t spr_wild;       // Ticket 277: came by itself (land or raid), so its kill can leave more than its own drop.
  uint16_t ghost[12];       // The ghost of a haunted home in this sprite slot: 1 + 4 * its record + its number (ticket 088c).
  uint8_t frozen[12];       // Ticket 265: frames each of them stays in ice.
  uint8_t spr_hp[12];       // Enemy HP per normal sprite slot (ticket 053): set from OwEnemyBySprite when a slot becomes alive.
  uint8_t arena;            // This zone is a boss room of the original game: its fight's slot in bosses + 1. 0 = the world (ticket 084b).
  uint16_t arena_floor;     // Where its players came from and go back to: the lantern's column and floor row in the world,
  int32_t arena_x;
  uint16_t arena_px, arena_py;  // and the room's entrance, where a fall puts them back.
  uint16_t tilt[kOwPlayers][2];      // On the tilting platform: where each extra player stands on it when it is level (ticket 084d).
  uint32_t snap_head;       // Journal position, only so a snapshot carries it (ticket 107): see OwSaveLoad.
  OwWorldEdits edits;       // Stored edits, sparse (107). NOT in snapshots: they hold snap_head and a load seeks the journal to it. The window's own edits are in g_ram until OwFlushWindow.
} OwState;
extern OwState g_ow;

// Jobs and blueprints use the well menu. Shops are dialogue lines.
static inline bool OwReading(bool solo) {
  return solo && g_ow.active && (g_ow.inv[0].open || g_ow.map.cursor[0].open || g_ow.chests.menu[0].index ||
                                g_ow.well_menu[0].open || g_ow.acts[0].bed_question || g_ow.dialogue.player[0].line);
}
bool OwSoloSession(void);
void OwAimLatch(void);

// The level on the screen is the world. False in a boss room, where tiles, camera, sprites and picture are the original's.
static inline bool OwWorldOn(void) { return g_ow.active && !g_ow.arena; }

// World coordinates. Setting fails for invalid rows or a full mask.
static inline bool OwStructSetNoBuild(int x, int y, bool on) {
  return OwMaskSet(&g_ow.no_build, x, y, on);
}

// The travel pipe to the castle: two columns wide, three rows high. True on it and on the ground under it.
enum { kCastlePipeHigh = 3 };
static inline bool OwCastlePipeAt(int x, int y) {
  int left = g_ow.story.pipe_x;
  return left && (unsigned)(x - left) < 2 && (unsigned)(OwSurface2(g_ow.seed, left) - y) <= kCastlePipeHigh;
}

static inline bool OwIsNoBuild(int x, int y) {
  int sx, sy;
  return g_ow.arena || OwMaskHas(&g_ow.no_build, x, y) || OwFortAt(g_ow.seed, x, y, &sx, &sy) ||
         OwFortBeanstalk(g_ow.seed, x, y) || OwCastlePipeAt(x, y);
}

// Public story API. Players are global 0..7, strongholds and keys are 1..7.
static inline void OwStoryFind(int n) {
  g_ow.story.found |= OwStoryBit(n);
  if (OwIsSide(n)) g_ow.story.minis |= OwStorySide(n, kOwMiniLookout);
  if (OwIsHouse(n)) g_ow.story.minis |= kOwMiniHouse << (n - kOwHouse);
}

static inline bool OwStoryBossBeaten(int n) {
  if (OwIsSide(n)) return (g_ow.story.minis & OwStorySide(n, kOwMiniCaptain)) != 0;
  if (OwIsHouse(n)) return g_ow.story.minis >> (n - kOwHouse) & kOwMiniBigBoo;
  return n == kOwBowser ? g_ow.story.bowser_beaten : n == kOwCastle ? g_ow.story.gate_open : (g_ow.story.beaten & OwStoryBit(n)) != 0;
}

static inline bool OwStoryHasKey(int player, int n) {
  return (unsigned)player < kOwPlayers && (g_ow.story.keys[player] & OwStoryBit(n)) != 0;
}

static inline bool OwStoryCastleOpen(void) {
  return g_ow.story.castle_open != 0;
}

// Days until Bowser is back for a rematch, which changes nothing in the world. 0: he is there. Worlds saved before v70: from day 7 on.
static inline int OwBowserAway(void) {
  uint32_t today = OwStoryToday(g_ow.clock), back = g_ow.story.won_day[0] + kOwBowserDays;
  return back > today ? back - today : 0;
}

// A boss awards its key once, even when revisited by a different player.
static inline bool OwStoryGiveKey(int player, int n) {
  uint8_t bit = OwStoryBit(n);
  if (n == kOwBowser && g_ow.story.gate_open && !g_ow.story.bowser_beaten)  // No key either.
    return g_ow.story.won_day[0] = OwStoryToday(g_ow.clock), (g_ow.story.bowser_beaten = 1);
  if (n == kOwCastle && OwStoryCastleOpen() && !g_ow.story.gate_open) {  // Larry has no key: the gate stays open, for everyone.
    g_ow.story.gate_open = 1;
    g_ow.story.last_key = n, g_ow.story.key_clock = g_ow.clock + 1;
    return true;
  }
  if ((unsigned)player >= kOwPlayers || !bit || OwStoryBossBeaten(n))
    return false;
  OwStoryFind(n);
  g_ow.story.beaten |= bit;
  for (int p = 0; p < kOwPlayers; p++)
    g_ow.story.keys[p] |= bit;
  g_ow.story.castle_open = g_ow.story.keys[player] == kOwAllKeys;
  g_ow.story.last_key = n, g_ow.story.key_clock = g_ow.clock + 1;
  return true;
}
bool OwIsResident(int player, int32_t village);
// Zones: g_ow_zones is true while the zones run; g_ow_zone_blob is true while one zone's
// state is saved, loaded or hashed, and then the world's edit store (shared by every zone) is left out.
extern bool g_ow_zones, g_ow_zone_blob;
struct SaveLoadInfo;
void OwSaveLoad(struct SaveLoadInfo *sli);
uint32_t OwHash(uint32_t h);  // FNV-1a continuation of h over the state.
void OwBoot(void);            // Runs the whole boot-to-level sequence once.
static inline uint8_t OwMergeMask(uint8_t m) { return g_ow.active ? m & ~0x40 : m; }  // Drops X from the X-into-Y merge.
const OwNpc *OwVillagerAt(int slot, int ahead);
// With player p loaded and its io_controller_* set: that player's buttons, screens and talks. Blanks the game's input while a screen is open.
void OwPlayerInput(int p);
enum { kWellClick = 16, kWellRows = 6 };
bool OwWellHere(int x);
bool OwWellClear(int x);  // The ground and the two cells over it are as the generator made them.
bool OwPipeOpen(const OwPipe *at, int rows);  // Room for a player to stand on it.
int OwPipeNth(const OwWellMenu *m, int n);     // The nth destination from there, or -1.
int OwWellList(int origin, int start, int *out, int capacity);
void OwGive(int p, uint8_t item, int n);  // Into the pack of slot p; what does not fit lies at their feet in a satchel.
void OwReturnHome(int player);
void OwLetGo(int slot);
bool OwFindBiome(int biome, int from, int want, int *spawn_x, int *row);  // The nearest one to the right of `from`; `want` rows into a pocket.
bool OwLastLight(int slot);       // HP of this player has just run out: true if a last light keeps them alive.
void OwPlayerBurnt(int damage);   // Lava: armor doesn't help, frost food or a frost charm halves it.
void OwPlayerHurt(int damage);    // Open-world hit (ticket 026): with the hit player loaded, takes damage HP or calls the stock kill.
void OwRespawn(void);       // Open-world death (ticket 027): with the dying player loaded, puts it back at the spawn point, full HP and invulnerable.
void OwSelfCheckFrame(uint32_t inputs);  // SMW_OW_SELFCHECK=1: after each plain frame; see ow_mode.c.
void OwShiftWorld(int screens);        // Shift every world X by whole screens (src/ow_shift.c); the re-base and the S2 test use it.
void OwShiftWorldY(int rows);          // Shift every world Y by whole rows (+ is down), ticket 103; src/ow_shift.c.
void OwShiftTestStep(void);            // SMW_OW_SHIFT_TEST: scene and shifts, once per frame.
void OwShiftTestAfterFrame(uint32_t inputs);  // SMW_OW_SHIFT_TEST=2: the diff run.
bool OwWalkPad(uint32_t *pad);  // SMW_OW_WALK=1: scripted pad for a long walk; false when not enabled.
void OwBootStep(void);        // Per-frame hook: runs OwBoot on the first frame.
uint8_t OwFindEnemySlot(uint8_t id);  // Low priority, with a free history for Wigglers. 0xff if full.
bool OwSpawnEnemy(uint8_t id, int x, int y);  // Window pixels. False when no suitable slot is free.
void OwSpawnGameStep(void);   // Per-frame hook (ticket 050): spawns enemies every 8 frames while in-level; see ow_spawn_game.c.

#endif
