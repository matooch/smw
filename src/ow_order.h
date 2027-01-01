#ifndef OW_ORDER_H
#define OW_ORDER_H

#include <stdint.h>

// A command of the server or the host (ticket 260). Every machine runs it on the same frame, so it is one more input:
// the network sends it ahead of its frame, and a rollback runs it again.
enum { kHomeWaitMs = 10000 };  // Ticket 274: between two times that someone is sent home.
enum { kOwOrderText = 43, kOwOrderBytes = 5 + kOwOrderText };
typedef struct OwOrder {
  uint32_t frame;
  uint8_t player;  // Whom it is for, by their place in the world.
  char text[kOwOrderText];  // As typed at the prompt, without the name. Empty: none.
} OwOrder;

#endif
