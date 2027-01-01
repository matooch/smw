#include "ow_say.h"
#include <stdio.h>
#include <string.h>

static char g_line[kSayKept][kSayLine];
static uint32_t g_since[kSayKept];
static unsigned g_count;

bool OwSayRead(char out[kSayText], const uint8_t *data, size_t size) {
  if (size != kSayText || data[kSayText - 1]) return false;
  bool blank = true;
  for (const uint8_t *c = data; *c; c++) {
    if (*c < 32 || *c > 126) return false;
    blank &= *c == ' ';
  }
  memcpy(out, data, kSayText);
  return !blank;
}

void OwSayLine(char out[kSayLine], const char *name, const char *text) {
  if (!name) {
    snprintf(out, kSayLine, "*SERVER* %s", text);
    return;
  }
  name += strspn(name, "* ");  // No player's line begins as the server's do.
  snprintf(out, kSayLine, "%.16s: %s", *name ? name : "?", text);
}

void OwSayAdd(const char *line, uint32_t now) {
  snprintf(g_line[g_count % kSayKept], kSayLine, "%s", line);
  g_since[g_count++ % kSayKept] = now;
}

const char *OwSayKept(int back) {
  return back < kSayKept && (unsigned)back < g_count ? g_line[(g_count - 1 - back) % kSayKept] : NULL;
}

const char *OwSayShown(int back, uint32_t now) {
  return back < kSayShown && OwSayKept(back) && now - g_since[(g_count - 1 - back) % kSayKept] < kSayMs ? OwSayKept(back) : NULL;
}

int OwSayBreak(const char *line, int wide) {
  int n = (int)strlen(line);
  if (n <= wide) return n;
  for (n = wide; n > 0 && line[n] != ' '; n--) {}
  return n ? n : wide;
}
