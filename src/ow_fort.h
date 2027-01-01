#ifndef OW_FORT_H
#define OW_FORT_H

// Strongholds (ticket 082, docs/open-world/STRONGHOLDS.md): the rooms from assets/forts/*.txt, where the generator puts
// them, and the state of their parts. Pure: no game headers, unit-tested in tests/ow_fort_test.c. The game side is
// ow_fort_game.c.
//
// A stronghold is named by its index f in the table of room files. Sheet cells (sx, sy) count from its top left corner;
// the apron outside the entrance has columns -kFortApron..-1. A cell's tile is generated for a fresh room; every change
// is a stored world edit that follows from OwForts through OwFortCell.
#include "ow_players.h"
#include <stdbool.h>
#include <stdint.h>
#include "ow_gen2.h"

enum {
  kFortSwitch, kFortBlock, kFortDoor, kFortLock, kFortPush, kFortTimed,  // The parts of ticket 083.
  kFortChest, kFortLantern, kFortExit, kFortPipe, kFortGate, kFortBoss, kFortEnemy,
  kFortCap,  // Ticket 086a: a mushroom cap that throws players up. Two cells wide, one part each.
  kFortRaft,  // Ticket 086b: three cells wide, solid from above only, floats on the room's water. x: its left cell, y: its lowest place.
  kFortBeat,  // Ticket 086c: a block that comes and goes with the room's clock.
  kFortLift,  // Ticket 086c: a cloud, three cells wide, solid from above only, that goes to and fro. x, y: where it starts, its left cell.
  // Ticket 087a. Only a lamp on a lit channel makes light that counts (OwFortLit): torches are for the eyes.
  kFortLamp, kFortShy, kFortGhost,  // Shy blocks are solid in the dark, ghost blocks in the light.
  kFortHatch, kFortOrder, kFortStart,  // Doors to a cell of the room; an order door has its turn, or leads to the start.
  kFortPortrait,
  kFortRing,  // Boos on a circle around the cell's lower right corner.
  // Ticket 087c.
  kFortCrusher,  // Two cells wide and high, no tile: solid to players on all sides. x, y: its lower left cell when it is up.
  kFortPlate,    // Its channel is on while something rests in its cell.
  kFortGuard,    // Ticket 089c: Reznor's wheel, its hub in the cell's upper left corner. Its channel goes on once he is beaten.
  kFortCaptain,
  kFortBigBoo,   // Ticket 088a: Big Boo's hall. Its channel goes on once he is beaten.
  kFortCloudGuy, kFortSwarm,
  kFortBell,     // Ticket 269: in a vault. It calls the beaten boss back.
  kFortNote      // Ticket 273: on a vault's wall, from who lived there.
};
static inline bool OwFortHost(int kind) { return kind == kFortCaptain || kind == kFortBigBoo || kind == kFortCloudGuy || kind == kFortSwarm; }
enum { kFortChestKey, kFortChestSupply, kFortChestReward };

typedef struct OwFortPart {
  uint8_t kind, x, y, channel;  // The bottom cell of a two-high part.
  uint8_t a, b;  // Block: solid while its channel is on; a = 1 for a bridge, which a finished room keeps. Push: the end cell. Timed: a = seconds. Chest: a = kFortChest*. Enemy: a =
                 // sprite. Chest and lock: b = their bit in OwFortSave. Cap: a = its right half, b = asleep while its channel is off.
                 // Switch: a = drawn as a valve. Door: a = seconds until it shuts again, or 0; b = a second channel it needs + 1, or 0.
                 // Lamp: a = seconds; on kFortTorch it burns for good, b = its bit in OwFortSave.locks. Shy and ghost: a = 1 if a finished room keeps it. Hatch, order: a, b = the cell they lead to.
                 // Portrait: a = it is a switch. Ring: a = radius in cells, b = places left out of kFortRingSize.
                 // Crusher: a = period in frames, b = the row it comes down to. Plate: a = seconds its channel stays on afterwards.
                 // Guard: a, b = the first and last column of the bridge under him, c = the row of the lava under that.
                 // Big Boo: a, b = the first and last column of his hall, c = the row of its floor.
  uint8_t c;     // Beat: solid while (clock + c) % a < b; channel 1: a hatch over a cap, which a finished room leaves open. Lift: a, b = where it turns back, c = seconds until its channel goes off, or 0;
                 // channel kFortChannels: it always runs. Chest: 1 = it falls like a push block, more = seconds its
                 // channel runs once the key is taken, and then the key goes back. Hatch: a real door. Order: its number.
                 // Ring: a quarter of its period in frames. Crusher: it is at clock + c in its period.
} OwFortPart;
typedef struct OwFortRoom {
  uint8_t x, y, w, h, first, count;  // Parts first..first + count - 1.
  uint8_t water, off, on, end;       // Channel + 1 of its water, or 0. Its top row while the channel is off, on, and in a finished room.
  // Ticket 087e: with a rate it is lava, which rises a row every so many frames, in the sheet columns left..right, while anyone is at
  // or past the column `start`, or has the key.
  uint8_t rate, start, left, right;
} OwFortRoom;
typedef struct OwFortDef {
  uint8_t number, w, h, entry, rooms;  // number: 1-7 as in OwStoryFind, 8 is the castle (kOwCastle), 10-12 are the ghost houses (kOwHouse). entry: the row players stand in to come in.
  const char *const *map;  // '#' castle stone, 'o' a coin, '?' a coin block, else air.
  const OwFortPart *parts;
  const OwFortRoom *room;
} OwFortDef;

enum { kFortCastle = 7, kFortCastlePipe = -7 };  // Bowser's castle: its index, and the left column of the travel pipe on its apron.
// Whatever counts, gives keys, or was placed before the houses came, stops at kFortStory.
enum { kFortStory = kFortCastle + 1, kFortHouse = kFortStory };  // The first of the ghost houses (ticket 088a), which stand on the surface.
enum { kFortLookout = 13, kFortNest = 14, kFortWreck = 15, kFortMax = 16, kFortUses = 8, kFortPushes = 8, kFortChannels = 4, kFortApron = 8, kFortTorch = 4, kFortEmptyFrames = 60, kFortBlink = 90 };

// Rooms are numbered from 1 here, as in the room files. Room 0 is the apron.
typedef struct OwFortSave {
  uint16_t finished;   // Bit n - 1: room n.
  uint8_t checkpoint;  // The room of the last lit lantern, or 0.
  uint8_t locks;       // Opened locks, one bit each; in the castle its torches that burn (kFortTorch).
  uint8_t chests[kOwPlayers];   // Opened supply chests of each global player.
} OwFortSave;

// A room that is not in its generated or finished state: someone is or was just in it. Zero is a free entry.
typedef struct OwFortUse {
  uint8_t fort, room;             // Index + 1; 0 = free.
  uint8_t channels;
  uint8_t closing;                // Going back to its start, or to its finished state; free once the tiles match.
  uint16_t timer[kFortChannels];  // Frames until the channel turns off.
  uint8_t push[kFortPushes][2];   // Sheet cells of the push blocks, in file order.
  uint16_t clock;                 // Frames since the room started.
  uint8_t empty;                  // Frames without a living player.
  uint8_t enemies;                // Enemies still to appear, one bit each.
  uint8_t fresh;                  // The room has just started.
  uint8_t dirty;                  // Some tiles do not match the state yet.
  uint16_t level;                 // The water's or lava's surface, in pixels from the sheet's top.
  uint16_t phase[kFortChannels];  // How far the lifts on each channel are on their round. Not saved. Those on none follow the clock.
} OwFortUse;

// Where a global player is, noted by the zone that runs them each frame.
typedef struct OwFortMan { uint8_t fort, room, alive, big; int16_t x, y; } OwFortMan;  // fort: index + 1. x, y: pixels from the sheet's corner.
typedef struct OwFortWarp { int16_t fort, x, y; } OwFortWarp;  // Where a player is being sent, as a sheet cell; fort 0 = nowhere.

typedef struct OwFortSlip { uint8_t wait, x, y; } OwFortSlip;  // A player on the way through a hatch: frames left, and the sheet cell. Not saved.

typedef struct OwForts {
  OwFortSave save[kFortMax];
  OwFortUse use[kFortUses];
  uint8_t key[kOwPlayers];      // Global player: index + 1 of the stronghold whose key they carry. Never an item, so it cannot leave.
  OwFortMan man[kOwPlayers];
  OwFortWarp warp[kOwPlayers];
  OwFortSlip slip[kOwPlayers];
  uint8_t rode[kOwPlayers];     // Ticket 087f: the room in whose lava an ember cloak has carried the player; until they are back at its start. Not saved.
  uint16_t place[kFortMax];  // Where each one stands: its candidate + 1, chosen once a world (OwFortChoose). 0 = not yet.
} OwForts;

int OwFortCount(void);
const OwFortDef *OwFortDefAt(int f);
const char *OwFortName(int number);  // NULL for a stronghold without a room file.
const char *OwFortNews(int number);  // What its key brings back.

// Placement and generation: pure functions of the seed.
typedef struct OwFortSite {
  int x, y;            // World cell of the sheet's top left corner.
  int left, top;       // The 80 x 60 rectangle of the forced biome; the castle's and a house's own corner.
  OwBiomeId biome;
  int stump, ground;   // Middle column of the hollow stump and its shaft, or of the apron without one; the ground row there.
} OwFortSite;
const OwFortSite *OwFortSiteAt(uint64_t seed, int f);
// The place (OwForts.place) for a world without one: the first where edits() finds nothing in the area whose terrain the
// stronghold changes, else the one with the least. NULL: a world without edits.
// `village`: around the first village, where a new world's players start, instead of column 16.
int OwFortChoose(uint64_t seed, int f, int (*edits)(int x0, int y0, int x1, int y1), bool village);
// The world's places, for every function here that takes a seed. True if they changed: what the generator made is stale.
bool OwFortSetPlaces(const uint16_t place[kFortMax]);
// The forced biome's rectangle at (x, y), or NULL. The tower and the castle have none.
const OwFortSite *OwFortRect(uint64_t seed, int x, int y);
// Index + 1 of the stronghold whose sheet or apron holds world cell (x, y), and the sheet cell; 0 outside.
int OwFortAt(uint64_t seed, int x, int y, int *sx, int *sy);
// True in the stump and shaft of a stronghold, walls included.
bool OwFortShaft(uint64_t seed, int x, int y);
// The beanstalk up to the cloud tower: 1 its stem, 2..6 its leaves from the left, 0 elsewhere.
int OwFortBeanstalk(uint64_t seed, int x, int y);
// A house's lot: levelled ground, a way through under the house, and steps up to its porch, in columns -kLotYard..w + kLotYard - 1
// from kLotRoof rows over the sheet down to the ground, kLotLegs rows under it.
enum { kLotYard = 12, kLotRoof = 12, kLotLegs = 4, kLotRamp = 12 };  // Ramp: columns on either side where the ground may lead up or down to it.
int OwFortHouseAt(uint64_t seed, int x, int y, int *sx, int *sy);  // Index + 1 of the house whose lot holds (x, y); 0 outside.
int OwFortHouseNear(uint64_t seed, int x, int d);  // Index + 1 of the house whose lot is within d columns of x, or 0.
// Writes the strongholds over a finished chunk; without `houses` only those of the story, for what must stay where it was before them.
void OwFortChunk(uint64_t seed, int cx, int cy, bool houses, uint8_t out[kOwChunk][kOwChunk]);

// State.
int OwFortRoomAt(int f, int sx, int sy);  // Room number, 0 on the apron, -1 outside and in the castle's solid parts.
static inline bool OwFortDone(const OwForts *s, int f, int room) { return room && s->save[f].finished >> (room - 1) & 1; }
const OwFortPart *OwFortGuardOf(int f, int room);  // NULL without one.
const OwFortUse *OwFortUseOf(const OwForts *s, int f, int room);
// The part whose cells include (sx, sy) as things stand; NULL for enemies, the boss and bare cells. *push is its index
// among the room's push blocks.
const OwFortPart *OwFortPartAt(const OwForts *s, int f, int sx, int sy, int *push);
bool OwFortOn(const OwForts *s, int f, int room, int channel);  // False in a finished room: its switches are dead.
bool OwFortBurns(const OwForts *s, int f, int room, const OwFortPart *lamp);  // Also false there, but for a torch.
bool OwFortPartSolid(const OwForts *s, int f, int room, const OwFortPart *p);
int OwFortTile(const OwForts *s, int f, int sx, int sy);  // Castle stone, water or air.
static inline bool OwFortCell(const OwForts *s, int f, int sx, int sy) { return OwFortTile(s, f, sx, sy) == kMatCastleStone; }
// Light (ticket 087a): from the room's lamps alone, and everywhere in a finished room.
enum { kFortLight = 25, kFortRingSize = 8, kFortSlipFrames = 20 };  // A lamp's radius squared, in cells.
bool OwFortLit(const OwForts *s, int f, int room, int sx, int sy);
static inline bool OwFortFalls(const OwFortPart *p) { return p->kind == kFortPush || (p->kind == kFortChest && p->c == 1); }  // It has a place in OwFortUse.push.
// Uses a hatch or an order door: true, and the cell it leads to. False if it is only paint.
bool OwFortEnter(OwForts *s, int f, int room, const OwFortPart *p, int *x, int *y);
bool OwFortRingBoo(const OwForts *s, int f, int room, const OwFortPart *ring, int i, int *x, int *y);  // Its middle in pixels, or false.
bool OwFortHaunted(int f, int room);  // Ghosts may stay: its file has one.
// Water (ticket 086b). Heights are pixels from the sheet's top.
enum { kFortDry = 0x7fff, kFortRaftWide = 3 };
int OwFortLevel(const OwForts *s, int f, int room);  // The surface, or kFortDry.
int OwFortRaftTop(const OwForts *s, int f, int room, const OwFortPart *raft);
static inline int OwFortLevelRow(int px) { return (px + 15) >> 4; }  // The first row that is wholly under a surface, or a raft's row.
// The top of the raft or lift under feet at (x, y) pixels, x the player's left edge, or -1. *dx: how far it has just gone sideways.
int OwFortRaftUnder(const OwForts *s, int f, int room, int x, int feet, int *dx);
// Lifts (ticket 086c). They move a pixel a frame and wait at both ends. x, y: pixels from the sheet's corner; returns the last step sideways.
enum { kFortLiftWait = 60, kFortBeatBlink = 30 };
int OwFortLiftAt(const OwForts *s, int f, int room, const OwFortPart *lift, int *x, int *y);
int OwFortBeatLeft(const OwForts *s, int f, int room, const OwFortPart *beat);  // Frames it stays solid, 0 while it is not.
// The room's water moves one pixel towards where its channel wants it, with the push blocks on its rafts. It waits while
// body() finds someone in a block's way.
void OwFortFlow(OwForts *s, int f, int room, bool (*body)(int f, int sx, int sy));
// Lava (ticket 087e). It rises in steps, a pixel a frame for the last 16 of a row's frames, and rests at its top row. Then, or once
// nobody is past its column any more, it drains and the room starts over.
enum { kFortKeyColumn = 255, kFortLavaRise = 16, kFortLavaRest = 240, kFortLavaDrain = 4 };
int OwFortLava(const OwForts *s, int f, int room, int sx);  // Its surface in the sheet column, or kFortDry.
int OwFortLavaLeft(const OwForts *s, int f, int room);  // Frames until it starts to rise again: 0 while it does, -1 when it will not.
// Crushers (ticket 087c). They wait, shake, fall 4 pixels a frame, rest and rise 1, all by the room's clock; a push block under
// one holds it up. Returns its lower edge in pixels from the sheet's top. *act: what it does.
enum { kFortCrushShake = 30, kFortCrushRest = 45 };
enum { kFortCrushUp, kFortCrushWarn, kFortCrushFall, kFortCrushDown };
int OwFortCrusherAt(const OwForts *s, int f, int room, const OwFortPart *crusher, int *act);
// The room's plates follow what rests on them: push blocks, and whoever rests() finds. True if a channel changed.
bool OwFortWeigh(OwForts *s, int f, int room, bool (*rests)(int f, int sx, int sy));
bool OwFortCanToggle(const OwForts *s, int f, int room, const OwFortPart *p);
bool OwFortToggle(OwForts *s, int f, int room, const OwFortPart *p);
bool OwFortKeyThere(const OwForts *s, int f, int room);  // The room's key chest is still full.
void OwFortTakeKey(OwForts *s, int f, int room, const OwFortPart *chest, int player);
int OwFortKeyLeft(const OwForts *s, int f);  // Frames until the key goes back; 0 for one that does not.
bool OwFortUnlock(OwForts *s, int f, int room, const OwFortPart *p, int player);
// Moves push block i of the room one cell if nothing is there; `blocked` says someone is.
bool OwFortMove(OwForts *s, int f, int room, int i, int dx, int dy, bool blocked);
bool OwFortBossRoom(int f, int room);
const OwFortPart *OwFortGateOf(int f, int room);  // Or NULL.
bool OwFortHoused(int f);  // Its boss has moved in: he has a room, or a vault behind his gate.
bool OwFortArenaGate(int f, int room);  // The room's gate leads to a boss with an arena of his own, and after him to the vault, the next room.
bool OwFortCapAwake(const OwForts *s, int f, int room, const OwFortPart *cap);  // Its channel is on and no push block rests on it.
bool OwFortBounces(const OwForts *s, int f, int sx, int sy);  // The cell is a cap that is awake.
int OwFortStalk(int f, int sx, int sy);  // The air under a cap, down to the ground: 1 under its left half, 2 under its right, else 0.
bool OwFortBossBeaten(OwForts *s, int f);  // Finishes the boss's room; its way out is open from now on. True the first time.
// One frame for everyone. Returns the strongholds (bit f) with a living player on the apron or inside.
unsigned OwFortTick(OwForts *s, int players);

// The saved part, little-endian and of fixed size (version 18 of the world file).
enum { kFortPlaceBytes = 2 * kFortMax, kFortPlaces = 600 };  // Saved apart from the rest since version 22. Places 601 to 1200: the same candidates around the first village.
static inline int OwFortSaveBytes(int forts) { return forts * 8 + kFortUses * 32 + 4; }
enum { kFortSaveBytes = kFortMax * 8 + kFortUses * 32 + 4 };
void OwFortPut(const OwForts *s, uint8_t *p);
bool OwFortGet(OwForts *s, const uint8_t *p, int forts);  // The first so many. False if a value cannot be right.

#endif
