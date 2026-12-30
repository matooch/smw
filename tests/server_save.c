// Print the two saved player records for the scripted multiplayer test.
#include "src/ow_save.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
  static OwSaveData data;
  FILE *file = argc == 2 ? fopen(argv[1], "rb") : NULL;
  if (!file || fseek(file, 0, SEEK_END)) return 1;
  long size = ftell(file);
  if (size <= 0 || fseek(file, 0, SEEK_SET)) return 1;
  uint8_t *bytes = malloc(size);
  if (!bytes || fread(bytes, 1, size, file) != (size_t)size) return 1;
  fclose(file);
  if (OwSaveParse(bytes, size, 12345, &data)) return 1;
  free(bytes);
  for (int p = 0; p < 2; p++) {
    OwPlayerRecord r = data.player[p];
    if (!r.zone) return 1;
    printf("%d %d", r.x0 * 16 + r.x, r.y0 * 16 + r.y);
    for (int i = 0; i < kOwSlots; i++)
      printf(" %d %d", data.inv[p].item[i], data.inv[p].count[i]);
    puts("");
  }
  OwSaveFree(&data);
  return 0;
}
