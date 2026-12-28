#ifndef OW_TOWN_H
#define OW_TOWN_H
#include "ow_farm.h"
#include "ow_folk.h"
#include "ow_haunt.h"
#include "ow_store.h"
#include "ow_village.h"

// Towns that players found (ticket 190). A town is its banner: it claims kTownReach columns to each side, and is named after
// the first of them, as a village is. Pure, unit-tested in tests/ow_town_test.c.
// kTownGap: from a claim to the next village or town, so that nobody sees both at once: a zone has the people of only one.
enum { kTownMax = 8, kTownReach = 48, kTownBeds = 8, kTownHomes = 5, kTownGap = 48, kTownWalk = 10 };
enum { kHomeEmpty, kHomeAsked, kHomeLived };  // Asked: a friend who comes when there is a house.
enum { kTownQuiet, kTownCame, kTownLeft };

// Someone who lives in a town. from, home, count, gen: who they are, as in the village they come from; a traveler's are the town's own.
typedef struct {
  int32_t from, bed_x, bed_y, door_x, floor;
  uint16_t gen;
  uint8_t state, home, count;
  uint8_t bad;       // Mornings the house was no house.
  int8_t west, east;  // How far from the door they can walk on its floor.
} OwResident;

// No padding: snapshots and hashes take the bytes.
typedef struct {
  int32_t x, y;        // The banner's cell.
  uint32_t founder;    // The global player who placed it.
  uint32_t day;        // Of the last morning worked out.
  uint32_t news_who;   // Who moved in or left that morning. Not saved.
  uint16_t arrivals;
  uint8_t level, news;
  OwResident home[kTownHomes];
} OwTownSite;
typedef struct { OwTownSite site[kTownMax]; uint32_t count; OwHaunts haunts; } OwTowns;  // In the order they were founded. haunts: of the villages too.

int OwTownAt(const OwTowns *t, int x);  // The town that claims column x, or -1.
int OwTownOf(const OwTowns *t, int32_t left);  // The town that starts at column left, or -1: a village.
// The village or the town at column x. A town nobody lives in has no count; no town has houses.
OwVillage OwSettlementAt(const OwTowns *t, uint64_t seed, int x);
// The number their face and name come from, and what they are like. count: of the village.
uint32_t OwWhoLives(const OwTowns *t, uint64_t seed, int32_t left, int home, int count, int gen, OwPersona *who);
// Why a banner can't stand at (x, y): NULL if it can, else a line to show.
const char *OwTownRefusal(const OwTowns *t, uint64_t seed, int x, int y);
bool OwTownAdd(OwTowns *t, int x, int y, int founder);  // Refuses a full list and claims that overlap.
void OwTownDrop(OwTowns *t, int i, OwFolks *f);  // Its people leave.

// The rooms with a bed in the claim, at most 24 rows from the banner's, west to east; returns how many (up to kTownBeds).
typedef struct { int x, y, needs; } OwTownBed;  // needs: OwHouseCheck's answer.
int OwTownHouses(const OwWorldEdits *edits, uint64_t seed, const OwTownSite *site, OwTownBed out[kTownBeds]);
bool OwPlayersHouse(const OwWorldEdits *edits, uint64_t seed, const OwBeds *beds, int x, int y);  // A player sleeps in the room with this bed.

void OwTownWalk(const OwWorldEdits *edits, uint64_t seed, OwResident *r);
// Once a day for every town, near a player or not: who leaves, who comes and what the town has become.
void OwTownMorning(OwTowns *t, int i, OwFolks *f, const OwWorldEdits *edits, const OwFarm *farm, const OwBeds *beds, uint64_t seed, uint32_t clock);
// Once a day for every empty home of a village or a town, after the towns' mornings: which became haunted, and which are done with
// (ticket 088c). chance: percent.
void OwHauntMorning(OwTowns *t, const OwFolks *f, const OwWorldEdits *edits, const OwClaims *claims, const OwBeds *beds, uint64_t seed,
                    uint32_t day, int chance);
// For tests: the home nearest to column x that is nobody's is haunted at once, and whoever lived there in a village is gone.
bool OwHauntNow(OwTowns *t, OwFolks *f, const OwWorldEdits *edits, const OwClaims *claims, const OwBeds *beds, uint64_t seed, int x, uint32_t clock);
// The player's nearest town with room for whoever lives there, or -1; also when they are already coming.
int OwInviteTo(const OwTowns *t, int player, int32_t left, int home);
void OwInvite(OwTownSite *s, int32_t left, int home, int count, int gen);
#endif
