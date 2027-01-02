#ifndef OW_SAVE_H
#define OW_SAVE_H

// Open-world save bytes (ticket 022; v2 029; v3 049; v4 102; v5 107; v6 117; v7 109b; v8 112; v9 114; v10 115; v11 132 or 131; v12 134 or 133; v13 135; v14 080; v15 081; v16 083; v17 155; v18 084; v19 160; v20 082; v21 085; v22 086a; v23 162; v24 167; v25 168; v27 169; v32 172; v33 171a; v34 pipes; v35 089a; v36 190; v38 088a; v41 191 step 1, v42 191; 28-31 were never used). Pure: no game headers, unit-tested in tests/ow_save_test.c.
// Ticket 107: a world is a folder saves/ow_<seed>/ with world.dat (the players, clock, window and the list of regions
// that have edits) and one file per region of 8x8 chunks (256 x 256 tiles) that has edits.
// All little-endian.
//   world.dat:  "SMWOW", version, seed u64, window_x0 i32, window_y0 u16, xpos u16, ypos u16, clock u32,
//               4 x (item[32], count[32], selected, equip, hp), 4 x (zone+1 u8 or 0, lives u8, x0 i32, y0 u16, x u16, y u16, coins u32), 4 x (npc u32, line u32), 64 x (left i32, talks u32), next u32, 4 x (village left i32, house+1 u8), 4 x (left i32, night u32, survivors u32), forced u32,
//               refill day u32, refill count u32, count x (x i32, y i32, day u32) [v11 refill or v12+],
//               chest count u32, chests (x i32, y i32, item[8], count[8]) [v11 chests, v12 integration or v13+],
//               0 u8, 0 u8 [v16+; until v20 the channels and count of 12-byte debug puzzle parts, now skipped]
//               no-build word count u32, words (aligned x i32, y i32, bits u32) [v15+]
//               found, beaten, castle open, 4 global player key masks (all u8, v14+, zero before that),
//               4 x (bed x i32, bed y i32, valid u8) [v12 bed branch or v13+],
//               4 x (helm u8, vest u8), purse day and count u32, 64 x (npc u32, left i32, spent[4] u16) [v17+],
//               gate open u8, Bowser beaten u8, mini-bosses u16, 4 x rewards taken u16 [v18+, zero before], the upper halves of those five [v71+],
//               villager count u32, villagers (left i32, died, hurt and day u32, gen u16, home u8, points[4], did[4], wound, grudge u8),
//               standing count u32, standings (left i32, warned[4] and since[4] u32, debt[4] u8) [v19+],
//               strongholds (OwFortPut, ow_fort.c) [v20+; 8 originally, 11 since v38, 13 since v64, 14 since v70, 16 since v71],
//               4 x (accessories[2] u8), clock + 1 of the last key u32 [v21+],
//               one place u16 per stronghold [v22+; v20 and v21 have the first one at its first place],
//               256 plots (x i32, planted/ watered u32, y u16, seed/flags u8) [v23+],
//               4 meals (wait/mining/armor/frost u16, food/eating u8) [v23+],
//               difficulty/count u8, 32 satchels (x i32, born u32, y i16, owner/death u8, 38 ids and counts, 33 before v45) [v24+],
//               awake well count u32 and 128 columns i32 [v25+],
//               last key u8 [v27+, did high nibbles hold last key heard],
//               [v32+] FIFO index u32, 128 pages (index i32, 32 x u16 masks), town count u32,
//               128 town coordinates and 4 pins (x i32, y i32, pin rows biased by one),
//               last Yoshi id u32, count u8, Yoshis (id, born, fed, hurt u32, nest x, y and place x, y i32, 8 x u8 [v33+], flee and cooldown u16 [v68+]),
//               travel pipe count u8, pipes (x i32, y i32) [v34+],
//               castle pipe's column i32 or 0, 4 x day + 1 of the last use of a last light u32 [v35+],
//               town count u8, 8 x (banner x i32, y i32, founder u8 [v36+], day u32, arrivals u16, level u8, 5 homes of kOwHomeBytes [v37+]),
//               last morning of the empty homes u32, count u8, empty and haunted homes of kOwHauntBytes [v40+; no v39],
//               byte count u32, jobs (OwJobsPut, ow_jobs.h) and blueprints (OwPlansPut, ow_plan.h) [v42+; v41 had jobs of 21 bytes], 4 x hearts in HP u8 [v44+], flow [v50+],
//               rules number u8 (ticket 229) [v60+, zero before], bit 4 landmarks [v69+], bits 5 lookout and 6 chests [v70+], bit 7 nest and wreck [v71+], bit 3 the last landmarks [v73+],
//               PvP u8 [v71+, bit 7 of rules in v67-70], rules2 u8 [v74+, bit 0 slopes, zero before],
//               a bed's "valid" byte holds the player's lesson (ow_lesson.h) from its second bit on [v68+],
//               the first village (day u32, left i32, here, news, trader, smith u8) [v63+, ticket 237, after the quests],
//               4 players x 4 quests (left i32, home, tier, count, used u8) [v61+, ticket 231; a villager record ends
//               with tier[4] from v61; a talk's line may be a quest's from v62],
//               8 x day + 1 of a boss's last rematch u32 [v70+],
//               region count u32, regions (rx i32, ry i32), FNV-1a 32.
//   region:     "SMWRG", 1, seed u64, rx i32, ry i32, edit count u32, edits (x u8, y u8 inside the region, tile u8) sorted
//               by (x, y), FNV-1a 32.
//   bundle:     "SMWBN", then pieces (u32 length, bytes): world.dat first, then every region. What a host sends a joiner.
// Version 65 has the whole of it twice: first with players 1-4, then with players 5-8 in their places and no regions, then the
// size of that second part, u32. From v72 the second half holds raids and building sites 5-8 instead of repeating 1-4.
// Version 50 adds flowing water to the work block (older: none). 44 to 49 are unused here.
// Version 11 lacks the bed respawn points (loads as invalid), version 10 lacks the coin block refill table (loads as count 0), version 8 lacks claims, version 7 lacks dialogue, version 6 lacks coins (loads as zero), version 5 lacks player records.
// Version 4 (one file saves/ow_<seed>.sav, u16 columns, at most 16384 edits) is converted by OwSaveParseV4; versions 1-3
// (the old generator's world) are refused and kept as .bad.
#include "ow_players.h"
#include <stdint.h>
#include "ow_chest.h"
#include "ow_nobuild.h"
#include "ow_fort.h"
#include <stddef.h>
#include "ow_inv.h"
#include "ow_raid.h"
#include "ow_dialogue.h"
#include "ow_village.h"
#include "ow_settle.h"
#include "ow_store.h"
#include "ow_refill.h"
#include "ow_farm.h"
#include "ow_satchel.h"
#include "ow_well.h"
#include "ow_town.h"
#include "ow_jobs.h"
#include "ow_flow.h"
#include "ow_quest.h"
#include "ow_map.h"
#include "ow_story.h"
#include "ow_yoshi.h"

typedef struct OwPlayerRecord {
  uint8_t zone, lives, keys;
  int32_t x0;
  uint16_t y0, x, y;
  uint32_t coins;
} OwPlayerRecord;

typedef struct OwSaveData {
  OwDialogue dialogue;
  OwClaims claims;
  OwNoBuild no_build;
  OwChestTable chests;
  OwRaids raids;
  OwSatchels satchels;
  OwFarm farm;
  OwExplored explored;
  OwWells wells;
  OwRefill refill;     // Coin block hits awaiting the once-per-day refill (ticket 132); v11 and newer.
  OwForts forts;       // Stronghold rooms (ticket 082); the enemies, players and warps are not saved.
  OwBeds beds;         // Per-player bed respawn points (ticket 133); v13 and the bed branch of v12.
  OwFolks folks;       // Villagers and village standings (ticket 160); v19 and newer.
  OwYoshis yoshis;     // Ticket 171a; v31.
  uint8_t found, beaten, castle_open, gate_open, bowser_beaten, last_key;
  uint32_t minis, rewards[kOwPlayers];  // Ticket 084; v18.
  uint32_t key_clock;          // Ticket 085; v21.
  int32_t pipe_x;              // Ticket 089a; v35, with the next one.
  uint32_t light_day[kOwPlayers];
  uint32_t won_day[kOwKeyCount + 1];  // Ticket 269; v70.
  OwTowns towns;               // Ticket 190; v36, with its people v37; empty homes v40.
  OwJobs jobs;                 // Ticket 191; v41, plans v42.
  OwPlans plans;
  OwFlow flow;                 // Ticket 227; v50.
  uint8_t rules2;  // Ground choice (v74).
  uint8_t rules;               // Ticket 229; v60. 0 in an older world.
  uint8_t pvp;                 // Ticket 260; v67.
  OwQuestLog quests;           // Ticket 231; v61.
  OwSettle settle;             // Ticket 237; v63. All zero in an older world: everybody is there.
  uint8_t lesson[kOwPlayers];  // Ticket 268; v68.
  OwPlayerRecord player[kOwPlayers];
  uint64_t seed;
  int32_t window_x0;
  uint16_t window_y0;   // World row of the window's table row 0 (ticket 102).
  uint16_t xpos, ypos;  // Player 1, in the window.
  uint32_t clock;       // Day/night clock at save time (ticket 049).
  OwInv inv[kOwPlayers];         // Only item, count, selected, equip, helm, vest and acc are saved; the rest loads as zero.
  uint8_t hp[kOwPlayers];        // Current HP per player (ticket 029); armor derives from gear.
  uint8_t hp_max[kOwPlayers];    // Ticket 216; v44, 20 before.
  uint32_t nregions;    // Regions that have a file.
  int32_t (*regions)[2];  // rx, ry; allocated by OwSaveParse (free with OwSaveFree), supplied by the caller to OwSaveSerialise.
} OwSaveData;

enum { kOwQuestBytes = 4 * kQuestSlots * 8, kOwSettleBytes = 12, kOwWonBytes = 4 * (kOwKeyCount + 1) };
enum { kOwSaveVersion = 74, kOwHauntBytes = 30, kOwHomeBytes = 24, kOwSiteBytes = 16 + kTownHomes * kOwHomeBytes, kOwTownBytes = 1 + kOwSiteBytes * kTownMax, kOwLightBytes = 20, kPipeBytes = 8, kYoshiOldBytes = 40, kYoshiBytes = 44, kMapBytes = 68 * kMapPages + 8 * kMapTowns + 40, kWellBytes = 4 + 4 * kWellMax, kBagBytes = 12 + 2 * kSatchelSlots, kSatchelBytes = 2 + kSatchelMax * kBagBytes, kFarmBytes = 16 * kFarmMax + 4 * 10, kOwAccBytes = 12, kOwFolkBytes = 33, kOwStandingBytes = 40, kOwBossBytes = 22, kOwMarketBytes = 4 * 2 + 8 + 16 * kOwTalkSites, kOwPartBytes = 12, kOwMaskBytes = 12, kOwStoryBytes = 7, kChestBytes = 8 + 2 * kChestSlots, kOwRaidBytes = kOwSavedSeats * 12 + 4, kOwClaimBytes = 4 * 5, kOwDialogueBytes = 4 * 8 + kOwTalkSites * 8 + 4, kOwRecordBytes = 16, kOwRegionVersion = 1, kOwV4MaxEdits = 16384, kOwRegionMaxEdits = kOwRegionTiles * kOwRegionTiles,
       kOwRefillHeadBytes = 8, kOwRefillEntryBytes = 12, kOwBedEntryBytes = 9, kOwBedBytes = 4 * kOwBedEntryBytes,
       kOwWorldHalfMax = kOwWonBytes + kOwSettleBytes + kOwQuestBytes + 3 + 4 + kOwJobsBytes + kOwPlansBytes + 4 + kFlowSaveBytes + kOwTownBytes + 5 + kHauntMax * kOwHauntBytes + kOwLightBytes + kMapBytes + 1 + 1 + kPipeMax * kPipeBytes + 5 + kYoshiMax * kYoshiBytes + kWellBytes + kSatchelBytes + kFarmBytes + 5 + 1 + 8 + 4 + 2 + 2 + 2 + 4 + 4 * (67 + kOwRecordBytes) + kOwDialogueBytes + kOwClaimBytes + kOwRaidBytes + kOwRefillHeadBytes + kOwRefillN * kOwRefillEntryBytes + 4 + kChestMax * kChestBytes + 2 + kFortSaveBytes + kOwAccBytes + kFortPlaceBytes + 4 + kOwMaskWords * kOwMaskBytes + kOwStoryBytes + kOwBedBytes + kOwMarketBytes + kOwBossBytes + 4 + kFolkMax * kOwFolkBytes + 4 + kStandingMax * kOwStandingBytes + 4 + 4 };  // Plus 8 bytes a region.
enum { kOwWorldFileMax = 2 * kOwWorldHalfMax + 4 };
enum { kOwRegionFileMax = 5 + 1 + 8 + 4 + 4 + 4 + kOwRegionMaxEdits * 3 + 4 };

// Writes world.dat; returns its size, or 0 if cap is too small.
size_t OwSaveSerialise(const OwSaveData *d, uint8_t *out, size_t cap);
// NULL and *out filled if the bytes are a valid world.dat for `seed`; else a reason (out is then undefined).
const char *OwSaveParse(const uint8_t *in, size_t n, uint64_t seed, OwSaveData *out);
void OwSaveFree(OwSaveData *d);
// A version 4 file: fills *out (no regions) and edits (sorted by (x, y)); else a reason.
const char *OwSaveParseV4(const uint8_t *in, size_t n, uint64_t seed, OwSaveData *out, OwEdit *edits, uint32_t *count);

size_t OwRegionSerialise(uint64_t seed, int rx, int ry, const OwEdit *e, uint32_t n, uint8_t *out, size_t cap);
const char *OwRegionParse(const uint8_t *in, size_t n, uint64_t seed, int *rx, int *ry, OwEdit *out, uint32_t *count);

size_t OwBundleStart(uint8_t *buf);                                   // Writes the header; returns its size.
size_t OwBundleAdd(uint8_t *buf, size_t used, const uint8_t *piece, size_t n);  // Appends a piece; returns the new size.
// Parses a bundle: *out from its world.dat and every region's edits loaded into store (OwStoreLoadEdit).
const char *OwBundleParse(const uint8_t *in, size_t n, uint64_t seed, OwSaveData *out, OwWorldEdits *store);

#endif
