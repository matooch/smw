#include "ow_worlds.h"
#include "ow_disk.h"
#include "ow_world.h"
#include <dirent.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define mkdir(p, mode) _mkdir(p)
#define lstat stat
#endif

uint64_t OwTextSeed(const char *text) {
  errno = 0;
  uint64_t n = strtoull(text, NULL, 10);
  if (*text && !text[strspn(text, "0123456789")] && !errno) return n;
  // FNV-1a on bytes, including case and spaces.
  n = UINT64_C(14695981039346656037);
  while (*text) n = (n ^ (unsigned char)*text++) * UINT64_C(1099511628211);
  return n;
}

static bool Missing(const char *path) {
  struct stat st;
  return lstat(path, &st) && errno == ENOENT;
}

bool OwInspectWorld(uint64_t seed, OwWorldInfo *out) {
  OwDisk disk = {0};
  snprintf(disk.dir, sizeof(disk.dir), "saves/ow_%" PRIu64, seed);
  *out = (OwWorldInfo){.seed = seed, .problem = "DAMAGED"};
  snprintf(out->name, sizeof(out->name), "World %" PRIu64, seed);
  char path[128];
  struct stat st;
  if (lstat(disk.dir, &st)) {
    if (errno != ENOENT) return true;
    snprintf(path, sizeof(path), "%s.sav", disk.dir);
    if (lstat(path, &st) || !S_ISREG(st.st_mode)) return false;
    out->legacy = true;
  } else {
    if (!S_ISDIR(st.st_mode)) return false;
    snprintf(path, sizeof(path), "%s/name.txt", disk.dir);
    FILE *f = !lstat(path, &st) && S_ISREG(st.st_mode) ? fopen(path, "rb") : NULL;
    if (f) {
      char name[sizeof(out->name)];
      if (fgets(name, sizeof(name), f)) {
        name[strcspn(name, "\r\n")] = 0;
        if (*name && strspn(name, " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-_") == strlen(name))
          strcpy(out->name, name);
      }
      fclose(f);
    }
    snprintf(path, sizeof(path), "%s/world.dat", disk.dir);
    if (Missing(path)) snprintf(path, sizeof(path), "%s/world.bak", disk.dir);
    if (lstat(path, &st) || !S_ISREG(st.st_mode)) return true;
  }
  out->seconds = st.st_mtime;
#ifdef __APPLE__
  out->nanos = st.st_mtimespec.tv_nsec;
#elif defined(__linux__)
  out->nanos = st.st_mtim.tv_nsec;
#endif
  OwSaveData data;
  size_t size;
  if (out->legacy) {
    uint8_t *bytes = OwDiskReadBytes(path, &size);
    OwEdit *edits = malloc(sizeof(*edits) * kOwV4MaxEdits);
    uint32_t count;
    bool ok = bytes && edits && !OwSaveParseV4(bytes, size, seed, &data, edits, &count);
    if (bytes && size > 5 && !memcmp(bytes, "SMWOW", 5) && bytes[5] < 4) out->problem = "TOO OLD TO OPEN";
    free(bytes);
    free(edits);
    if (!ok) return true;
  } else {
    // A valid backup must not hide a damaged or future commit marker.
    bool backup = strstr(path, ".bak") != NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return true;
    unsigned char header[6];
    if (backup) fseek(f, 9, SEEK_SET);
    if (fread(header, 1, 6, f) == 6 && !memcmp(header, "SMWOW", 5) && header[5] > kOwSaveVersion)
      out->problem = "NEWER VERSION";
    fclose(f);
    if (!strcmp(out->problem, "NEWER VERSION")) return true;
    OwWorldEdits store = {0};
    uint8_t *bundle = OwDiskLoad(&disk, seed, &size, &data, &store);
    OwStoreFree(&store);
    if (!bundle) return true;
    free(bundle);
    if (!backup && disk.source != kDiskCurrent) {
      OwSaveFree(&data);
      return true;
    }
  }
  out->problem = NULL;
  out->day = data.clock / kOwDayFrames + 1;
  out->difficulty = data.satchels.difficulty;
  out->width = OwWorldWidth(data.rules);
  for (unsigned bits = data.beaten & 127; bits; bits >>= 1) out->keys += bits & 1;
  OwSaveFree(&data);
  return true;
}

static int Newest(const void *p, const void *q) {
  const OwWorldInfo *a = p, *b = q;
  if (a->seconds != b->seconds) return a->seconds > b->seconds ? -1 : 1;
  if (a->nanos != b->nanos) return a->nanos > b->nanos ? -1 : 1;
  return (a->seed > b->seed) - (a->seed < b->seed);
}

int OwListWorlds(OwWorldInfo **list) {
  *list = NULL;
  DIR *dir = opendir("saves");
  if (!dir) return -1;
  int n = 0;
  struct dirent *entry;
  while ((entry = readdir(dir))) {
    const char *s = entry->d_name;
    if (strncmp(s, "ow_", 3)) continue;
    uint64_t seed = strtoull(s + 3, NULL, 10);
    char canonical[40];
    bool legacy = strchr(s, '.') != NULL;
    snprintf(canonical, sizeof(canonical), "ow_%" PRIu64 "%s", seed, legacy ? ".sav" : "");
    OwWorldInfo w;
    if (strcmp(s, canonical) || !OwInspectWorld(seed, &w) || w.legacy != legacy) continue;
    OwWorldInfo *next = realloc(*list, (n + 1) * sizeof(w));
    if (!next) {
      free(*list);
      *list = NULL;
      n = -1;
      break;
    }
    *list = next;
    next[n++] = w;
  }
  closedir(dir);
  if (n > 1) qsort(*list, n, sizeof(**list), Newest);
  return n;
}

bool OwNameWorld(uint64_t seed, const char *name) {
  char path[96], tmp[100];
  snprintf(path, sizeof(path), "saves/ow_%" PRIu64 "/name.txt", seed);
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  FILE *f = fopen(tmp, "wbx");
  if (!f) return false;
  bool ok = fprintf(f, "%s\n", name) >= 0;
  if (fclose(f) == 0 && ok && !rename(tmp, path)) return true;
  remove(tmp);
  return false;
}

const char *OwCreateWorld(uint64_t seed, const char *name) {
  char path[96];
  snprintf(path, sizeof(path), "saves/ow_%" PRIu64 ".sav", seed);
  if (!Missing(path)) return "SEED ALREADY IN USE";
  path[strlen(path) - 4] = 0;
  if (mkdir(path, 0700)) return errno == EEXIST ? "SEED ALREADY IN USE" : "CANNOT CREATE WORLD";
  if (*name && !OwNameWorld(seed, name)) return "CANNOT SAVE NAME";
  return NULL;
}

bool OwTrashWorld(uint64_t seed) {
  char path[96], target[128];
  struct stat st;
  snprintf(path, sizeof(path), "saves/ow_%" PRIu64, seed);
  if ((mkdir("saves/trash", 0700) && errno != EEXIST) ||
      lstat("saves/trash", &st) || !S_ISDIR(st.st_mode)) return false;
  for (unsigned i = 0; ; i++) {
    snprintf(target, sizeof(target), "saves/trash/ow_%" PRIu64 "-%u", seed, i);
    if (!lstat(target, &st)) continue;
    return errno == ENOENT && !rename(path, target);
  }
}
