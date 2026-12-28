// Ticket 143. world.dat is the commit marker. Before touching any live region,
// publish a checked copy of the entire previous world, then unlink the marker.
// Until the final rename, readers can only load the independent backup.
#include "ow_disk.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#include <fcntl.h>
#endif

static bool Continue(OwDisk *disk) { return !disk->stop || !disk->stop(); }

uint8_t *OwDiskReadBytes(const char *path, size_t *n) {
  FILE *f = fopen(path, "rb");
  *n = 0;
  if (!f) {
    if (errno != ENOENT) *n = 1;
    return NULL;
  }
  long len = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
  uint8_t *p = len > 0 ? malloc((size_t)len) : NULL;
  if (!p || fseek(f, 0, SEEK_SET) || fread(p, 1, len, f) != (size_t)len) {
    free(p);
    p = NULL;
  }
  fclose(f);
  *n = p ? (size_t)len : 1;
  return p;
}

static void RegionPath(char path[160], OwDisk *disk, int x, int y) {
  snprintf(path, 160, "%s/r_%d_%d.dat", disk->dir, x, y);
}

static uint8_t *ReadCurrent(OwDisk *disk, uint64_t seed, size_t *size, OwSaveData *d) {
  char path[160];
  snprintf(path, sizeof(path), "%s/world.dat", disk->dir);
  uint8_t *world = OwDiskReadBytes(path, size);
  if (!world) return NULL;
  const char *why = OwSaveParse(world, *size, seed, d);
  if (why) {
    fprintf(stderr, "Open world: %s: %s\n", path, why);
    free(world);
    return NULL;
  }
  uint8_t *bundle = malloc(9 + *size);
  if (bundle) {
    OwBundleStart(bundle);
    *size = OwBundleAdd(bundle, 5, world, *size);
  }
  free(world);
  for (uint32_t i = 0; bundle && i < d->nregions; i++) {
    RegionPath(path, disk, d->regions[i][0], d->regions[i][1]);
    size_t n;
    uint8_t *r = OwDiskReadBytes(path, &n);
    static OwEdit edits[kOwRegionMaxEdits];
    int x, y;
    uint32_t count;
    if (!r || OwRegionParse(r, n, seed, &x, &y, edits, &count) ||
        x != d->regions[i][0] || y != d->regions[i][1] || *size > SIZE_MAX - 4 - n) {
      fprintf(stderr, "Open world: missing or damaged %s\n", path);
      free(r);
      free(bundle);
      bundle = NULL;
      break;
    }
    uint8_t *next = realloc(bundle, *size + 4 + n);
    if (next)
      *size = OwBundleAdd(next, *size, r, n);
    else
      free(bundle);
    bundle = next;
    free(r);
  }
  if (!bundle) OwSaveFree(d);
  return bundle;
}

uint8_t *OwDiskLoad(OwDisk *disk, uint64_t seed, size_t *size, OwSaveData *d, OwWorldEdits *store) {
  OwSaveData manifest;
  uint8_t *p = ReadCurrent(disk, seed, size, &manifest);
  if (p) {
    OwSaveFree(&manifest);
    if (!OwBundleParse(p, *size, seed, d, store)) {
      disk->source = kDiskCurrent;
      return p;
    }
    OwStoreFree(store);
    free(p);
  }
  bool missing = !*size;
  char path[160];
  snprintf(path, sizeof(path), "%s/world.bak", disk->dir);
  p = OwDiskReadBytes(path, size);
  if (p && !OwBundleParse(p, *size, seed, d, store)) {
    disk->source = kDiskBackup;
    fprintf(stderr, "Open world: loaded backup %s\n", path);
    return p;
  }
  free(p);
  OwStoreFree(store);
  disk->source = missing && !*size ? kDiskEmpty : kDiskBlocked;
  *size = 0;
  return NULL;
}

static bool SyncDir(OwDisk *disk) {
#ifndef _WIN32
  int fd = open(disk->dir, O_RDONLY);
  if (fd < 0) return false;
  int result = fsync(fd);
  close(fd);
  if (result) return false;
#endif
  return Continue(disk);
}

static bool Stage(OwDisk *disk, const char *path, const uint8_t *bytes, size_t n) {
  char tmp[180];
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  if (!n) return false;
  FILE *f = fopen(tmp, "wb");
  if (!f) return false;
  bool ok = fwrite(bytes, 1, n, f) == n && fflush(f) == 0;
#ifdef _WIN32
  if (ok) ok = _commit(_fileno(f)) == 0;
#else
  if (ok) ok = fsync(fileno(f)) == 0;
#endif
  return fclose(f) == 0 && ok && Continue(disk);
}

static bool Publish(OwDisk *disk, const char *path) {
  char tmp[180];
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
#ifdef _WIN32
  return MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) && Continue(disk);
#else
  return rename(tmp, path) == 0 && Continue(disk);
#endif
}

static uint32_t RegionIndex(int32_t (*list)[2], uint32_t count, int x, int y) {
  uint32_t i = 0;
  while (i < count && (list[i][0] != x || list[i][1] != y)) i++;
  return i;
}

static bool Commit(OwDisk *disk, OwSaveData *d, const OwWorldEdits *store, const OwPend *pend,
                   uint32_t np, int32_t (*changed)[2], uint32_t count, uint8_t *old, size_t len) {
  char path[160], world[160];
  snprintf(world, sizeof(world), "%s/world.dat", disk->dir);
  for (uint32_t i = 0; i < count; i++) {
    int x = changed[i][0], y = changed[i][1];
    static OwEdit edits[kOwRegionMaxEdits];
    static uint8_t bytes[kOwRegionFileMax];
    uint32_t n = OwStoreRegionEdits(store, pend, np, x, y, edits);
    uint32_t j = RegionIndex(d->regions, d->nregions, x, y);
    if (!n) {
      if (j < d->nregions) {
        d->nregions--;
        if (j != d->nregions) memcpy(d->regions[j], d->regions[d->nregions], sizeof(*d->regions));
      }
      continue;
    }
    RegionPath(path, disk, x, y);
    if (!Stage(disk, path, bytes, OwRegionSerialise(d->seed, x, y, edits, n, bytes, sizeof(bytes)))) return false;
    if (j == d->nregions) {
      memcpy(d->regions[j], changed[i], sizeof(*d->regions));
      d->nregions++;
    }
  }
  size_t cap = kOwWorldFileMax + (size_t)d->nregions * 8;
  uint8_t *buf = malloc(cap);
  bool ok = buf && Stage(disk, world, buf, OwSaveSerialise(d, buf, cap));
  free(buf);
  if (!ok) return false;
  if (old) {
    snprintf(path, sizeof(path), "%s/world.bak", disk->dir);
    if (!Stage(disk, path, old, len) || !Publish(disk, path) || !SyncDir(disk)) return false;
  }
  if (disk->source != kDiskEmpty) {
    if (remove(world) && errno != ENOENT) return false;
    disk->source = kDiskBackup;
    if (!Continue(disk) || !SyncDir(disk)) return false;
  }
  for (uint32_t i = 0; i < count; i++) {
    int x = changed[i][0], y = changed[i][1];
    RegionPath(path, disk, x, y);
    uint32_t j = RegionIndex(d->regions, d->nregions, x, y);
    if (j == d->nregions) {
      if (remove(path) && errno != ENOENT) return false;
      if (!Continue(disk)) return false;
    } else if (!Publish(disk, path)) return false;
  }
  if (!SyncDir(disk) || !Publish(disk, world)) return false;
  disk->source = kDiskCurrent;
  return SyncDir(disk);
}

bool OwDiskSave(OwDisk *disk, OwSaveData *data, const OwWorldEdits *store, const OwPend *pend,
                uint32_t np, int32_t (*changed)[2], uint32_t count) {
  if (disk->source == kDiskBlocked) return false;
  OwSaveData d = *data;
  d.regions = NULL;
  d.nregions = 0;
  size_t len = 0;
  uint8_t *old = NULL;
  if (disk->source == kDiskCurrent) {
    OwSaveData previous;
    old = ReadCurrent(disk, d.seed, &len, &previous);
    if (!old) return false;
    d.regions = previous.regions;
    d.nregions = previous.nregions;
  }
  // Recovery cannot reuse even clean region files. Include all occupied
  // chunks, also on an in-process retry after the marker was removed.
  int32_t (*all)[2] = NULL;
  if (disk->source == kDiskBackup) {
    all = malloc(((size_t)count + store->chunks + 1) * sizeof(*all));
    if (!all) return false;
    if (count) memcpy(all, changed, count * sizeof(*all));
    changed = all;
    for (uint32_t i = 0; i < store->cap; i++) {
      const OwChunkEdits *c = store->slot[i];
      if (!c || !c->count) continue;
      int x = OwRegionOf(c->cx * kOwStoreChunk), y = OwRegionOf(c->cy * kOwStoreChunk);
      uint32_t j = RegionIndex(all, count, x, y);
      if (j == count) {
        all[j][0] = x;
        all[j][1] = y;
        count++;
      }
    }
  }
  size_t capacity = (size_t)d.nregions + count;
  void *regions = realloc(d.regions, (capacity + 1) * sizeof(*d.regions));
  bool ok = false;
  if (regions) {
    d.regions = regions;
    ok = Commit(disk, &d, store, pend, np, changed, count, old, len);
    if (ok) data->nregions = d.nregions;
  }
  free(all);
  free(old);
  OwSaveFree(&d);
  return ok;
}
