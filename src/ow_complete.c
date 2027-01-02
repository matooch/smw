// Ticket 305: the pure part of finishing a name at the command prompt. Pure: see ow_complete.h.
#include "ow_complete.h"

#include <string.h>

// The longest start every name in the list shares with `typed`: the typed part itself, then the letters that all of
// them go on with, a space included.
OwCompletion OwComplete(const char *typed, const char *const *names, size_t count) {
  OwCompletion out = {0};
  size_t typed_len = strlen(typed);
  if (typed_len >= sizeof(out.word)) typed_len = sizeof(out.word) - 1;  // The word holds at most kOwCompleteList - 1 letters.
  size_t common = 0;
  bool exact = false;
  for (size_t i = 0; i < count; i++) {  // Which names the typed part starts, and whether one is the typed part.
    size_t n = 0;
    while (n < typed_len && n < strlen(names[i]) && names[i][n] == typed[n]) n++;
    if (n != typed_len) continue;
    out.candidates++;
    if (out.candidates > kOwCompleteList) out.out_of_room = true;
    if (!strcmp(names[i], typed)) exact = true;
  }
  if (!out.candidates) return out;
  out.exact = exact;
  for (size_t j = typed_len; j < sizeof(out.word) - 1; j++) {  // Then the letters that all of them go on with, past the typed part.
    char letter = names[0][j];
    if (!letter) break;
    bool all = true;
    for (size_t i = 0; i < count; i++) {
      size_t n = 0;
      while (n < typed_len && n < strlen(names[i]) && names[i][n] == typed[n]) n++;
      if (n != typed_len) continue;
      if (j >= strlen(names[i]) || names[i][j] != letter) all = false;  // A name that ends here ends the start.
    }
    if (!all) break;
    out.word[j] = letter;
    common = j + 1;
  }
  if (common <= typed_len) return out;  // The common start is only what was typed.
  memcpy(out.word, typed, typed_len);
  out.word[common] = 0;
  return out;
}
