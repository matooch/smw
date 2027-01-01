#include "test.h"
#include "ow_say.h"
#include <string.h>

static void Run(void) {
  char out[kSayText];
  uint8_t in[kSayText + 1] = "Hello, over there!";
  CHECK(OwSayRead(out, in, kSayText) && !strcmp(out, "Hello, over there!"));
  CHECK(!OwSayRead(out, in, kSayText + 1) && !OwSayRead(out, in, kSayText - 1) && !OwSayRead(out, in, 0));
  in[3] = '\n';
  CHECK(!OwSayRead(out, in, kSayText));
  in[3] = 0x1b;
  CHECK(!OwSayRead(out, in, kSayText));
  in[3] = 0xff;
  CHECK(!OwSayRead(out, in, kSayText));
  memset(in, 'x', sizeof(in));  // No end.
  CHECK(!OwSayRead(out, in, kSayText));
  memset(in, 0, sizeof(in));
  CHECK(!OwSayRead(out, in, kSayText));
  in[0] = in[1] = ' ';
  CHECK(!OwSayRead(out, in, kSayText));

  CHECK(!OwSayKept(0) && !OwSayShown(0, 0));
  char line[200];
  memset(line, 'y', sizeof(line) - 1), line[199] = 0;
  OwSayAdd(line, 0);
  CHECK(strlen(OwSayKept(0)) == kSayLine - 1);
  for (int i = 0; i < 10; i++) OwSayAdd((char[]){'a' + i, 0}, 1000 * i);
  CHECK(!strcmp(OwSayKept(0), "j") && !strcmp(OwSayKept(7), "c") && !OwSayKept(8));
  CHECK(!strcmp(OwSayShown(3, 9000), "g") && !OwSayShown(4, 9000));
  CHECK(!OwSayShown(3, 6000 + kSayMs) && OwSayShown(0, 9000 + kSayMs - 1) && !OwSayShown(0, 9000 + kSayMs));

  CHECK(OwSayBreak("one two three", 40) == 13 && OwSayBreak("one two three", 9) == 7 && OwSayBreak("onetwothree", 5) == 5);

  char said[kSayLine];
  OwSayLine(said, NULL, "BED TIME");
  CHECK(!strcmp(said, "*SERVER* BED TIME"));
  OwSayLine(said, "SERVER", "HI");
  CHECK(!strcmp(said, "SERVER: HI"));
  OwSayLine(said, "* *SERVER*", "HI");  // A player's name cannot start the line as the server does.
  CHECK(!strcmp(said, "SERVER*: HI"));
  OwSayLine(said, "**", "HI");
  CHECK(!strcmp(said, "?: HI"));
}

TEST_MAIN(Run())
