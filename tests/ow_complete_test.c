// Ticket 305: the pure part of finishing a name at the command prompt (ow_complete.h).
#include "test.h"
#include "ow_complete.h"
#include <string.h>

#define COUNTOF(a) (sizeof(a) / sizeof(*(a)))

static void Run(void) {
  static char many[13][10];
  static const char *kMany[13];
  static const char *const kItems[] = {"COPPER ORE", "COPPER BAR", "COPPER PICK", "COPPER AXE"};
  static const char *const kOne[] = {"COPPER PICK"};
  static const char *const kBoo[] = {"BOO", "BOOMERANG"};
  static const char *const kFull[] = {"XXXXXXXXXXXXX"};
  char full[13];
  OwCompletion c;

  c = OwComplete("GO", kMany, 0);  // No candidate at all.
  CHECK(c.candidates == 0 && !c.word[0] && !c.exact && !c.out_of_room);

  c = OwComplete("COPPER PICK", kOne, COUNTOF(kOne));  // One candidate: it is the whole name already.
  CHECK(c.candidates == 1 && c.exact && !c.word[0]);
  c = OwComplete("COPPER P", kOne, COUNTOF(kOne));  // One candidate: it grows to the whole name.
  CHECK(c.candidates == 1 && !strcmp(c.word, "COPPER PICK") && !c.exact);

  c = OwComplete("COPPER ", kItems, COUNTOF(kItems));  // Several, and the common start adds nothing.
  CHECK(c.candidates == 4 && !c.out_of_room && !c.word[0] && !c.exact);
  c = OwComplete("COP", kItems, COUNTOF(kItems));  // Several: it grows to their longest common start.
  CHECK(c.candidates == 4 && !strcmp(c.word, "COPPER ") && !c.exact);

  c = OwComplete("BOO", kBoo, COUNTOF(kBoo));  // An exact name that is also the start of another.
  CHECK(c.candidates == 2 && c.exact && !c.word[0]);
  c = OwComplete("BOOMERANG", kBoo, COUNTOF(kBoo));  // The exact name, complete.
  CHECK(c.candidates == 1 && c.exact && !c.word[0]);

  memset(full, 'X', sizeof(full) - 1), full[sizeof(full) - 1] = 0;  // A full buffer: the name is 13 letters, the word holds 11.
  c = OwComplete(full, kFull, COUNTOF(kFull));
  CHECK(c.candidates == 1 && !c.exact && !c.word[0]);
  c = OwComplete("XXXXXXXXXXXX", kFull, COUNTOF(kFull));  // 12 letters: the name is longer, but the word holds no more.
  CHECK(c.candidates == 1 && !c.exact && !c.word[0]);

  for (size_t i = 0; i < COUNTOF(kMany); i++) {  // More than kOwCompleteList candidates: the caller lists at most that many.
    snprintf(many[i], sizeof(many[i]), "NAME %zu", i + 1);
    kMany[i] = many[i];
  }
  c = OwComplete("NA", kMany, COUNTOF(kMany));
  CHECK(c.candidates == 13 && c.out_of_room && !strcmp(c.word, "NAME "));
}

TEST_MAIN(Run())
