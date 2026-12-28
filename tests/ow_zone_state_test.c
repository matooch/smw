#include "test.h"
#include "ow_zone_state.h"
#include "ow_store.h"

int main(void) {
  Meta m = {0};
  OwWorldEdits edits = {0};
  OwStoreSet(&edits, -1000000, 42, 2);
  m.head = OwStoreHead(&edits);
  m.zone[0].used = m.zone[3].used = 1;
  m.zone[3].slot_player[0] = 2;
  m.zone[3].cursor = m.head;
  m.lives[2] = 4;
  uint8_t a[3] = {1,2,3}, b[3] = {4,5,6}, *images[kMaxZones] = {a, NULL, NULL, b};
  uint8_t bytes[sizeof(m) + 6];
  CHECK(OwZoneBytes(&m, 3) == sizeof(bytes));
  OwZoneTransfer(&m, images, 3, bytes, 0);
  OwStoreSet(&edits, -1000000, 42, 3);
  memset(&m, 0, sizeof(m));
  a[1] = b[2] = 0;
  OwZoneTransfer(&m, images, 3, bytes, 1);
  CHECK(a[1] == 2 && b[2] == 6 && m.zone[3].slot_player[0] == 2 && m.lives[2] == 4);
  CHECK(OwStoreSeek(&edits, m.head) && m.zone[3].cursor == m.head);
  uint8_t tile;
  CHECK(OwStoreFind(&edits, -1000000, 42, &tile) && tile == 2);
  OwStoreFree(&edits);
  if (!g_fail) puts("ok");
  return g_fail != 0;
}
