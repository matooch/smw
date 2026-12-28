#ifndef OW_WORLDS_H
#define OW_WORLDS_H
#include <stdint.h>
#include <stdbool.h>

typedef struct OwWorldInfo {
  uint64_t seed;
  int64_t seconds;
  long nanos;
  unsigned day, keys, difficulty;
  int width;
  char name[27];
  const char *problem;
  bool legacy;
} OwWorldInfo;

// Desktop filesystem operations, relative to the selected data directory.
uint64_t OwTextSeed(const char *text);
int OwListWorlds(OwWorldInfo **list);
bool OwInspectWorld(uint64_t seed, OwWorldInfo *out);
const char *OwCreateWorld(uint64_t seed, const char *name);
bool OwNameWorld(uint64_t seed, const char *name);
bool OwTrashWorld(uint64_t seed);
#endif
