#ifndef OW_LANDMARK_H
#define OW_LANDMARK_H

#include "ow_world.h"
#include <stdbool.h>

// Floor at (x,y), except the geode whose centre is (x,y).
enum { kTower = 1, kCamp, kCaravan, kGeode, kElder, kCrater, kGiant, kKite, kForge, kLandmarkKinds };
typedef struct { int kind, x, y; } OwLandmark;
void OwLandmarkForget(void);
int OwLandmarkPitch(int kind);
OwLandmark OwLandmarkIn(uint64_t seed, int kind, int band);
OwLandmark OwLandmarkAt(uint64_t seed, int x, int y, int tile);
void OwLandmarkChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]);
int OwLandmarkFort(uint64_t seed, int x, unsigned found);
int OwDiaryPocket(uint64_t seed, int x, int y, int *way);

#endif
