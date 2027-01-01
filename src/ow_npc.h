#ifndef OW_NPC_H
#define OW_NPC_H
#include <stdint.h>
#include "ow_folk.h"
#include "ow_jobs.h"
#include "ow_settle.h"

// Reserved conversation id for the shared cavern stock (saved in OwTalk).
#define kOwCaveTrader UINT32_MAX

enum { kNpcTrader, kNpcSmith, kNpcGuide, kNpcInnkeeper, kNpcRoles };
enum { kNpcIdle, kNpcWalk, kNpcGoHome, kNpcInside, kNpcScared, kNpcHurt, kNpcRaise, kNpcStrike,  // Raise, strike: the two halves of a swing.
       kNpcGone };  // Dead, and nobody has moved in yet.
typedef struct {
  uint32_t id;
  uint32_t who;      // Face and name. The same as id, except that every cavern trader shares one id and one stock.
  int16_t x, door;   // Left pixel relative to village left.
  uint8_t home, role, state, facing_left;
  uint8_t graves, emote, hp, hp_max;
  int32_t floor;     // World row. In a town each has their own.
  OwPersona persona;
  uint8_t pad;       // Snapshots and hashes take the bytes: no hidden padding.
} OwNpc;

typedef struct {
  int32_t left, right, floor;  // World tiles.
  int count;
  OwNpc actors[5];
} OwTown;

// Where everyone is. Steps the villagers who are off their daily walk, once a frame.
// jobs: what those of players' towns do all day, or NULL.
// near: the column of a player, to choose between a village and a town of players that are both in the window.
void OwNpcStep(OwTown *town, OwFolks *folks, const OwTowns *towns, uint64_t seed, int x0, int y0, int near, uint32_t clock, const OwJobs *jobs,
               const OwSettle *settle);  // Ticket 237: NULL or nothing in it: everybody is there.
const OwNpc *OwTownFind(const OwTown *town, uint32_t id);  // NULL when they are not here, or dead.
// Dialogue hook. Player centre and feet in pixels relative to the window.
const OwNpc *OwNpcTalkTarget(const OwTown *town, int x0, int y0, int x, int feet);
#endif
