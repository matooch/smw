#include <assert.h>
#include "ow_mode.h"

OwState g_ow;

#define CHECK_SCREEN(field) do { \
  g_ow.field = 1; \
  assert(OwReading(true)); \
  assert(!OwReading(false)); \
  g_ow.field = 0; \
  assert(!OwReading(true)); \
} while (0)

int main(void) {
  g_ow.active = true;
  g_ow.sleeping[0] = g_ow.well_menu[0].pending = g_ow.inv[0].quiet = 1;
  assert(!OwReading(true));
  CHECK_SCREEN(inv[0].open);
  CHECK_SCREEN(map.cursor[0].open);
  CHECK_SCREEN(chests.menu[0].index);
  CHECK_SCREEN(well_menu[0].open);
  CHECK_SCREEN(acts[0].bed_question);
  CHECK_SCREEN(dialogue.player[0].line);
  return 0;
}
