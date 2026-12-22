#include "test.h"
#include "ow_disk.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define MakeDir(path) _mkdir(path)
#define rmdir _rmdir
#define getpid _getpid
#else
#include <sys/stat.h>
#include <unistd.h>
#define MakeDir(path) mkdir(path, 0700)
#endif

static int step, limit;
static bool Stop(void) { return ++step == limit; }
static char dir[96];
static int32_t first[][2] = {{0, 0}, {1, 0}, {-1, 0}};
static int32_t changed[][2] = {{0, 0}, {1, 0}, {2, 0}};
static OwPend pending = {512, 0, 3};

static void Clean(void) {
  const char *names[] = {"world.dat", "world.bak", "r_0_0.dat", "r_1_0.dat", "r_2_0.dat", "r_-1_0.dat"};
  for (int i = 0; i < 6; i++) {
    char path[160];
    snprintf(path, sizeof(path), "%s/%s", dir, names[i]);
    remove(path);
    strcat(path, ".tmp");
    remove(path);
  }
}

static OwDisk Start(OwWorldEdits *s) {
  OwDisk disk = {0};
  strcpy(disk.dir, dir);
  OwStoreSet(s, 0, 0, 1);
  OwStoreSet(s, 256, 0, 1);
  OwStoreSet(s, -1, 0, 1);
  OwSaveData d = {.seed = 42, .clock = 11};
  CHECK(OwDiskSave(&disk, &d, s, NULL, 0, first, 3));
  OwStoreSet(s, 0, 0, 3);
  OwStoreSet(s, 256, 0, kOwNoEdit);
  return disk;
}

static bool Update(OwDisk *disk, OwWorldEdits *s) {
  OwSaveData d = {.seed = 42, .clock = 22};
  return OwDiskSave(disk, &d, s, &pending, 1, changed, 3);
}

// Discard all writer state. Check a replacement, deletion, addition and clean region.
static OwDisk Reload(OwWorldEdits *s, bool newer) {
  OwDisk disk = {0};
  strcpy(disk.dir, dir);
  OwSaveData d = {0};
  size_t len;
  OwStoreFree(s);
  uint8_t *bundle = OwDiskLoad(&disk, 42, &len, &d, s);
  CHECK(bundle && len && d.clock == (newer ? 22 : 11));
  CHECK(d.nregions == 3 && s->count == 3);
  uint8_t t;
  CHECK(OwStoreFind(s, -1, 0, &t) && t == 1);
  CHECK(OwStoreFind(s, 0, 0, &t) && t == (newer ? 3 : 1));
  CHECK(OwStoreFind(s, 256, 0, &t) == !newer && (newer || t == 1));
  CHECK(OwStoreFind(s, 512, 0, &t) == newer && (!newer || t == 3));
  free(bundle);
  OwSaveFree(&d);
  return disk;
}

int main(void) {
  snprintf(dir, sizeof(dir), "tests/bin/save-%d", (int)getpid());
  if (MakeDir(dir)) return 1;
  OwWorldEdits s = {0};
  int steps = 0;
  for (limit = 0; limit <= steps; limit++) {
    OwDisk disk = Start(&s);
    disk.stop = Stop;
    step = 0;
    bool complete = Update(&disk, &s);
    if (!limit) steps = step;  // Count every step in a successful save first.
    CHECK(complete == (limit == 0));
    CHECK(step == (limit ? limit : steps));
    // The last two steps are publication and the final directory sync.
    Reload(&s, complete || limit >= steps - 1);
    OwStoreFree(&s);
    Clean();
  }
  printf("reloaded after %d interrupted steps\n", steps);
  OwDisk disk = Start(&s);
  char path[160];
  snprintf(path, sizeof(path), "%s/world.bak.tmp", dir);
  CHECK(MakeDir(path) == 0);  // A real fopen failure, even when running as root.
  CHECK(!Update(&disk, &s));
  CHECK(rmdir(path) == 0);
  OwWorldEdits check = {0};
  CHECK(Reload(&check, false).source == kDiskCurrent);
  OwStoreFree(&check);
  CHECK(Update(&disk, &s));
  snprintf(path, sizeof(path), "%s/r_-1_0.dat", dir);
  FILE *f = fopen(path, "wb");
  if (!f) return 1;
  fputs("damage to a clean region", f);
  fclose(f);
  disk = Reload(&s, false);
  CHECK(disk.source == kDiskBackup);
  OwSaveData d = {.seed = 42, .clock = 11};
  CHECK(OwDiskSave(&disk, &d, &s, NULL, 0, NULL, 0));
  CHECK(Reload(&s, false).source == kDiskCurrent);
  snprintf(path, sizeof(path), "%s/world.dat", dir);
  f = fopen(path, "wb");
  if (!f) return 1;
  fputs("damaged manifest", f);
  fclose(f);
  CHECK(Reload(&s, false).source == kDiskBackup);
  snprintf(path, sizeof(path), "%s/world.bak", dir);
  CHECK(remove(path) == 0);
  size_t len;
  OwStoreFree(&s);
  CHECK(!OwDiskLoad(&disk, 42, &len, &d, &s));
  CHECK(disk.source == kDiskBlocked && !Update(&disk, &s));
  OwStoreFree(&s);
  Clean();
  CHECK(rmdir(dir) == 0);
  if (g_fail) return 1;
  puts("ok");
  return 0;
}
