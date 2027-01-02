// Ticket 305: the pure part of finishing a name at the command prompt (ow_complete.h).
#include "test.h"
#include "ow_complete.h"
#include <string.h>

static void Run(void) {
  static const char *const kNames[] = {"COPPER ORE", NULL, "COPPER PICKAXE", "BOO", "BOOMERANG", "COPPER PLATE"};
  char out[32], small[5];
  CHECK(OwComplete("GO", kNames, 6, out, sizeof(out)) == 0 && !out[0]);
  CHECK(OwComplete("COPPER PI", kNames, 6, out, sizeof(out)) == 1 && !strcmp(out, "COPPER PICKAXE"));
  CHECK(OwComplete("CO", kNames, 6, out, sizeof(out)) == 3 && !strcmp(out, "COPPER "));
  CHECK(OwComplete("COPPER P", kNames, 6, out, sizeof(out)) == 2 && !strcmp(out, "COPPER P"));
  CHECK(OwComplete("BOO", kNames, 6, out, sizeof(out)) == 2 && !strcmp(out, "BOO"));  // Also the start of another.
  CHECK(OwComplete("BOOM", kNames, 6, out, sizeof(out)) == 1 && !strcmp(out, "BOOMERANG"));
  CHECK(OwComplete("COPPER PI", kNames, 6, small, sizeof(small)) == 1 && !strcmp(small, "COPP"));  // Never past the end.
}

TEST_MAIN(Run())
