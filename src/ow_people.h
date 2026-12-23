#ifndef OW_PEOPLE_H
#define OW_PEOPLE_H
#include "ow_pack_layout.h"

// A compact chest still shows both sides. A compact quote sits below its list.
static inline OwHudRect OwPeopleRow(OwHudRect b, int side, int row, bool full) {
  int w = (b.w - 16) / 2;
  return (OwHudRect){b.x + 6 + side * (w + 4), b.y + 21 + row * 18, full ? b.w - 12 : w, 16};
}

static inline int OwPeopleStart(int cursor, int rows) {
  return cursor >= rows ? cursor - rows + 1 : 0;
}
#endif
