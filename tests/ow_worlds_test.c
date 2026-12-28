#include "test.h"
#include "ow_worlds.h"
#include "ow_disk.h"
#include "ow_world.h"
#include "ow_village.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

static void TestWorlds(void) {
  CHECK(OwTextSeed("hello") == UINT64_C(0xa430d84680aabd0b));
  CHECK(OwTextSeed("00042") == 42 && OwTextSeed("18446744073709551615") == UINT64_MAX);
  char dir[] = "/tmp/ow159-XXXXXX";
  if (!mkdtemp(dir) || chdir(dir) || mkdir("saves", 0700)) { CHECK(false); return; }
  CHECK(!OwCreateWorld(9, "Lake"));
  CHECK(OwCreateWorld(9, "Other"));
  OwDisk disk = {.dir = "saves/ow_9"};
  OwWorldEdits store = {0};
  OwSaveData data = {.seed = 9, .clock = 36000, .rules = kOwMedium};
  OwWorldSetRules(data.rules);
  data.claims.house[0] = 1;
  data.claims.left[0] = OwVillageAt(data.seed, kOwWorldCenter).left;
  OwWorldSetRules(1);
  CHECK(OwDiskSave(&disk, &data, &store, NULL, 0, NULL, 0));
  for (int i = 1; i <= 2; i++) {
    CHECK(!OwCreateWorld(i, ""));
    char path[64];
    snprintf(path, sizeof(path), "saves/ow_%d/world.dat", i);
    FILE *f = fopen(path, "wb");
    fprintf(f, "SMWOW%c", i == 2 ? kOwSaveVersion + 1 : 35);
    fclose(f);
    utime(path, &(struct utimbuf){i, i});
  }
  const char *paths[] = {"saves", "saves/ow_9", "saves/ow_9/world.dat", "saves/ow_9/name.txt",
                         "saves/ow_1", "saves/ow_1/world.dat", "saves/ow_2", "saves/ow_2/world.dat"};
  struct stat before[8], after;
  for (int i = 0; i < 8; i++) CHECK(!stat(paths[i], &before[i]));
  OwWorldInfo *list;
  int n = OwListWorlds(&list);
  CHECK(n == 3 && OwWorldRules() == 1);
  if (n == 3) {
    CHECK(list[0].seed == 9 && !strcmp(list[0].name, "Lake") && list[0].day == 2 && list[0].width == 6400 && !list[0].problem);
    CHECK(list[1].seed == 2 && !strcmp(list[1].problem, "NEWER VERSION"));
    CHECK(list[2].seed == 1 && !strcmp(list[2].problem, "DAMAGED"));
  }
  free(list);
  for (int i = 0; i < 8; i++)
    CHECK(!stat(paths[i], &after) && before[i].st_mtime == after.st_mtime &&
          before[i].st_ino == after.st_ino && before[i].st_size == after.st_size);
  CHECK(!mkdir("saves/trash", 0700) && !mkdir("saves/trash/ow_9-0", 0700));
  CHECK(OwTrashWorld(9) && !stat("saves/trash/ow_9-1/world.dat", &after));
  remove("saves/trash/ow_9-1/world.dat");
  remove("saves/trash/ow_9-1/name.txt");
  rmdir("saves/trash/ow_9-1");
  rmdir("saves/trash/ow_9-0");
  rmdir("saves/trash");
  for (int i = 7; i >= 4; i--) remove(paths[i]);
  rmdir("saves");
  chdir("/");
  rmdir(dir);
}
TEST_MAIN(TestWorlds())
