#include "ow_complete.h"

#include <stdio.h>
#include <string.h>

int OwComplete(const char *typed, const char *const *names, int count, char *out, size_t size) {
  int found = 0;
  out[0] = 0;
  for (int i = 0; i < count; i++) {
    if (!names[i] || strncmp(names[i], typed, strlen(typed))) continue;
    if (!found++) {
      snprintf(out, size, "%s", names[i]);
    } else {
      size_t n = 0;
      while (out[n] && out[n] == names[i][n]) n++;
      out[n] = 0;
    }
  }
  return found;
}
