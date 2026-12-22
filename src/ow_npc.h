#ifndef OW_NPC_H
#define OW_NPC_H
#include <stdint.h>

// Reserved conversation id for the shared cavern stock (saved in OwTalk).
#define kOwCaveTrader UINT32_MAX

enum { kNpcTrader, kNpcSmith, kNpcGuide, kNpcInnkeeper, kNpcRoles };
enum { kNpcIdle, kNpcWalk, kNpcGoHome, kNpcInside };
typedef struct {
  uint32_t id;
  int16_t x;  // Left pixel relative to village left.
  uint8_t home, role, state, facing_left;
} OwNpc;

typedef struct {
  int32_t left, floor;  // World tiles.
  int count;
  OwNpc actors[5];
} OwTown;

void OwNpcStep(OwTown *town, uint64_t seed, int x0, int y0, uint32_t clock);
// Dialogue hook. Player centre and feet in pixels relative to the window.
const OwNpc *OwNpcTalkTarget(const OwTown *town, int x0, int y0, int x, int feet);
#endif
