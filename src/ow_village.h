#ifndef OW_VILLAGE_H
#define OW_VILLAGE_H

#include "ow_players.h"
#include "ow_gen2.h"
#include <stdbool.h>

// Inclusive world bounds. All houses share the village floor row.
typedef struct { int left, right, top; } OwHouse;
typedef struct {
	int left, right, floor, count;  // count == 0 outside a village
	OwHouse houses[6];
} OwVillage;

// Indexed by global player. Zero means unclaimed, otherwise house index + 1.
typedef struct {
	int32_t left[kOwPlayers];
	uint8_t house[kOwPlayers];
} OwClaims;

// Per-player bed respawn point (ticket 133): world column and floor row of the last bed used.
// Valid means the point may be used; a respawn checks the tile is still a bed.
typedef struct {
	int32_t x[kOwPlayers];
	int32_t y[kOwPlayers];
	uint8_t valid[kOwPlayers];
} OwBeds;

bool OwClaim(OwClaims *claims, int player, const OwVillage *v, int x, unsigned haunted);  // haunted: bit per house nobody can move into.
bool OwCanBuild(const OwClaims *claims, int player, const OwVillage *v, int x, int y);
OwVillage OwVillageAt(uint64_t seed, int x);
OwVillage OwOutpostAt(uint64_t seed, int x);
void OwOutpostForget(void);  // See OwWorldForget.
OwVillage OwNearestOutpost(uint64_t seed, int x);
int OwNearestVillageStart(uint64_t seed, int x);
// Ticket 138: the name of the village or outpost that starts at column left.
// Two syllables of at most 6 letters each, so 12 letters + NUL fits kOwVillageNameSize.
enum { kOwVillageNameSize = 13 };
void OwVillageName(uint64_t seed, int left, char out[kOwVillageNameSize]);
bool OwWellBaseClear(uint64_t seed, int x, int y);
void OwWorldChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]);
bool OwTroveAt(uint64_t seed, int x, int y);  // Ticket 278: one of the scattered chests. Makes a chunk: not for every frame.

#endif
