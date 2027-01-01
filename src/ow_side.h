#ifndef OW_SIDE_H
#define OW_SIDE_H

// The fights of the side strongholds after the lookout (ticket 279, BOSSES.md 11.2 and 11.3). ow_side_boss.c is pure, as
// ow_boss.c is; ow_side_game.c has the players, what they hit with, and the drawing.
#include "ow_boss.h"

// ---- The cloud guy. body[0]: the bottom of his cloud. step: passes since he last laughed. shot[i]: an egg or a Spiny, x in px,
// spot[i]: its feet over the floor, hit: 0 while it falls, then 1 + its cloud, or 1 + kNestClouds for the floor; pad: how fast it falls.
// body[1].x, .y in px: what the lightning strikes. spots: who it has hit already.
enum { kNestClouds = 5, kNestCloudWide = 64, kGuyEggs = 3, kGuyEggShown = 30 };
typedef struct OwNestCloud { int16_t x, y; } OwNestCloud;  // Its left end and top, px from the arena's left wall and floor.
extern const OwNestCloud kNestCloud[kNestClouds];
extern const OwBossState kCloudGuyStates[kBossStates];
void OwCloudGuyBegin(OwBoss *b);
void OwCloudGuyStep(OwBoss *b);
int OwCloudGuyEgg(const OwBoss *b);  // Frames until the egg in his hand falls, or 0.
int OwCloudGuyGust(const OwBoss *b);  // The way he blows everyone, or 0.
bool OwCloudGuyBolt(const OwBoss *b, int x, int feet);  // The lightning is on this player.

// The swarm uses one body for the school. Its fish share their positions between collision and drawing.
extern const OwBossState kSwarmStates[kBossStates];
void OwSwarmStep(OwBoss *b);
int OwSwarmSize(const OwBoss *b);
void OwSwarmFish(const OwBoss *b, int i, int *x, int *y);
bool OwSwarmTouches(const OwBoss *b, int x, int y, int w, int h);

// ---- Game side.
struct Line;
void OwSideMeet(OwBoss *b, int player, int x, int feet);  // The loaded player, in the fight; px from the arena's corner.
bool OwSideToolHit(OwBoss *b, int x, int y, int w, int h);  // What is not his body: Spinies and eggs.
void OwSideLine(const struct Line *l, const OwBoss *b, int left);  // l->y from the floor, left: the arena's on the screen.
void OwSideScript(int slot, const OwBoss *b, unsigned t, uint32_t *pad);  // Plays the fight.

#endif
