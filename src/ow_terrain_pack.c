#include "ow_terrain_pack.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PACKS 64

static int s_tried, s_count;
static uint8_t *s_data;
static OwTerrainPackData s_packs[MAX_PACKS];

static void Load(void) {
  static const char *const kFiles[] = {"ow_terrain.dat", "assets/ow_terrain.dat"};
  size_t len = 0;
  s_tried = 1;
  for (int i = 0; i < 2 && !s_data; ++i) {
    FILE *f = fopen(kFiles[i], "rb");
    if (!f)
      continue;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    s_data = n > 0 ? malloc((size_t)n) : NULL;
    if (s_data && fread(s_data, 1, (size_t)n, f) == (size_t)n)
      len = (size_t)n;
    else {
      free(s_data);
      s_data = NULL;
    }
    fclose(f);
  }
  if (!s_data) {
    fprintf(stderr, "ow_terrain.dat not found: open-world terrain falls back to SMW pieces.\n");
    return;
  }
  size_t pos = 16 + 256;
  uint32_t version, count;
  if (len < pos || memcmp(s_data, "OWTERRPK", 8))
    goto bad;
  memcpy(&version, s_data + 8, 4);
  memcpy(&count, s_data + 12, 4);
  if (version != 1 || count > MAX_PACKS)
    goto bad;
  for (uint32_t i = 0; i < count; ++i) {
    OwTerrainPackData *p = &s_packs[i];
    if (pos + 28 > len)
      goto bad;
    memcpy(p->name, s_data + pos, 24);
    p->name[24] = 0;
    memcpy(&p->registry_id, s_data + pos + 24, 2);
    memcpy(&p->used_tiles, s_data + pos + 26, 2);
    pos += 28;
    size_t size = 24 * (size_t)p->used_tiles + 14 + 8 * OW_TERRAIN_FRAMES;
    if (pos + size > len)
      goto bad;
    p->tiles = s_data + pos;
    p->palette = (const uint16_t *)(s_data + pos + 24 * (size_t)p->used_tiles);  // pos is even: 2-aligned
    p->frames = p->palette + 7;
    pos += size;
  }
  s_count = (int)count;
  return;
bad:
  fprintf(stderr, "Ignoring ow_terrain.dat: it is not a valid file.\n");
  free(s_data);
  s_data = NULL;
}

int OwTerrainPackCount(void) {
  if (!s_tried)
    Load();
  return s_count;
}

const OwTerrainPackData *OwTerrainPackAt(int index) {
  return index >= 0 && index < OwTerrainPackCount() ? &s_packs[index] : NULL;
}

const OwTerrainPackData *OwTerrainPack(const char *name) {
  for (int i = 0; i < OwTerrainPackCount(); ++i)
    if (!strcmp(s_packs[i].name, name))
      return &s_packs[i];
  return NULL;
}

const uint8_t *OwTerrainMaskToFrame(void) {
  return OwTerrainPackCount() ? s_data + 16 : NULL;
}
