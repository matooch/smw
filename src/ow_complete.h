#ifndef OW_COMPLETE_H
#define OW_COMPLETE_H

// Ticket 305: the pure part of finishing a name at the command prompt. Given a typed string and the names that can
// follow it, it gives the longest common start and the number of candidates. Pure: no game headers, no SDL.
#include <stdbool.h>
#include <stddef.h>

typedef struct OwCompletion {
  char word[12];    // The longest common start of the candidates; empty when there are none or it adds nothing.
  int candidates;   // How many names the typed part starts with.
  bool exact;       // One name is exactly the typed part (it is also the start of another name at most).
  bool out_of_room; // The candidates do not fit: the prompt lists at most kOwCompleteList of them.
} OwCompletion;

enum { kOwCompleteList = 12 };  // Names the prompt lists before it says "...".

// The longest start every name in the list shares with `typed`, 0..sizeof(out.word) - 1; the number of names the typed
// part starts with, `exact` when one is the typed part, and `out_of_room` when the list is longer than kOwCompleteList.
OwCompletion OwComplete(const char *typed, const char *const *names, size_t count);

#endif
