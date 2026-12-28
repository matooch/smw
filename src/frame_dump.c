// Frame dump tool (ticket 013): writes the rendered frame to a 24-bit BMP so agents
// can check visuals without a screenshot (Claude reads the PNG that `sips -s format
// png` converts it to). SMW_SHOT=FRAME:PATH[:quit] and SMW_SHOT_EVERY=N:DIR; see
// frame_dump.h. Plain C only: no SDL, no ROM, no new dependencies.
#include "frame_dump.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { kMaxPath = 1024 };

typedef struct {
  bool enabled;
  long frame;  // SMW_SHOT's FRAME, counted from 1.
  char path[kMaxPath];
  bool quit;  // The :quit suffix: exit with code 0 right after writing.
} FrameShot;

typedef struct {
  bool enabled;
  long every;  // SMW_SHOT_EVERY's N.
  char dir[kMaxPath];
} FrameEvery;

static FrameShot g_shot;
static FrameEvery g_every;
static long g_drawn;  // Drawn frames so far, counted from 1.

// Parses a positive decimal integer; returns false when the text is not one.
static bool ParseCount(const char *text, size_t len, long *out) {
  if (len == 0 || len > 15)
    return false;
  char buf[16];
  memcpy(buf, text, len);
  buf[len] = 0;
  char *end;
  long value = strtol(buf, &end, 10);
  if (*end != 0 || value < 1)
    return false;
  *out = value;
  return true;
}

// Copies text into dst, NUL-terminated, truncated to kMaxPath - 1.
static void CopyPath(char *dst, const char *text, size_t len) {
  if (len > (size_t)kMaxPath - 1)
    len = kMaxPath - 1;
  memcpy(dst, text, len);
  dst[len] = 0;
}

static void Put16(uint8_t *p, int v) {
  p[0] = (uint8_t)(v & 0xff);
  p[1] = (uint8_t)((v >> 8) & 0xff);
}

static void Put32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v & 0xff);
  p[1] = (uint8_t)((v >> 8) & 0xff);
  p[2] = (uint8_t)((v >> 16) & 0xff);
  p[3] = (uint8_t)((v >> 24) & 0xff);
}

// Writes the native-size area of pixel_buffer as a 24-bit BMP. The buffer is the
// game's ARGB8888 drawing surface (uint32_t 0x00RRGGBB, as main.c's CopyPpuPixels and
// LerpPixel write it); render_scale is the buffer's upscale, 1 when there is none.
// BMP rows run bottom-up, BGR, padded to 4 bytes.
static bool WriteBmp(const char *path, const uint8_t *pixels, size_t pitch, int width, int height, int scale) {
  if (width < 1 || height < 1 || scale < 1)
    return false;
  size_t row_bytes = (size_t)width * 3;
  size_t padded = (row_bytes + 3) & ~(size_t)3;
  uint8_t header[54];
  header[0] = 'B';
  header[1] = 'M';
  Put32(header + 2, (uint32_t)(54 + padded * (size_t)height));  // File size.
  Put32(header + 6, 0);                                       // Reserved.
  Put32(header + 10, 54);                                     // Pixel data offset.
  Put32(header + 14, 40);                                     // BITMAPINFOHEADER size.
  Put32(header + 18, (uint32_t)width);
  Put32(header + 22, (uint32_t)height);  // Positive: bottom-up rows.
  Put16(header + 26, 1);               // Planes.
  Put16(header + 28, 24);              // Bits per pixel.
  Put32(header + 30, 0);               // BI_rgb.
  Put32(header + 34, 0);               // Image size: 0 for BI_rgb.
  Put32(header + 38, 0);
  Put32(header + 42, 0);
  Put32(header + 46, 0);
  Put32(header + 50, 0);
  uint8_t *row = malloc(padded);
  if (!row)
    return false;
  FILE *file = fopen(path, "wb");
  if (file) {
    bool ok = fwrite(header, 1, sizeof(header), file) == sizeof(header);
    for (int y = height - 1; ok && y >= 0; y--) {  // Bottom-up: the last source row first.
      for (int x = 0; x < width; x++) {
        const uint8_t *src = pixels + (size_t)y * scale * pitch + (size_t)x * scale * 4;
        uint32_t pixel;
        memcpy(&pixel, src, sizeof(pixel));
        row[x * 3 + 0] = (uint8_t)(pixel & 0xff);        // Blue.
        row[x * 3 + 1] = (uint8_t)((pixel >> 8) & 0xff);  // Green.
        row[x * 3 + 2] = (uint8_t)((pixel >> 16) & 0xff);  // Red.
      }
      memset(row + row_bytes, 0, padded - row_bytes);
      ok = fwrite(row, 1, padded, file) == padded;
    }
    if (fclose(file) != 0)
      ok = false;
    if (!ok)
      fprintf(stderr, "SMW_SHOT: could not write %s\n", path);
  } else {
    fprintf(stderr, "SMW_SHOT: could not open %s\n", path);
  }
  free(row);
  return file != NULL;
}

void FrameDumpInit(void) {
  const char *env = getenv("SMW_SHOT");
  if (env && *env) {
    size_t len = strlen(env);
    // The optional :quit suffix; a path may contain colons, so only the first
    // colon separates FRAME from PATH.
    if (len >= 5 && strcmp(env + len - 5, ":quit") == 0) {
      g_shot.quit = true;
      len -= 5;
    }
    const char *colon = strchr(env, ':');
    long frame;
    if (!colon || colon == env || colon - env >= (long)len || !ParseCount(env, (size_t)(colon - env), &frame) ||
        (size_t)(len - (colon + 1 - env)) == 0) {
      fprintf(stderr, "SMW_SHOT: expected FRAME:PATH[:quit], got \"%s\"\n", env);
    } else {
      g_shot.enabled = true;
      g_shot.frame = frame;
      CopyPath(g_shot.path, colon + 1, len - (size_t)(colon + 1 - env));
    }
  }
  env = getenv("SMW_SHOT_EVERY");
  if (env && *env) {
    const char *colon = strchr(env, ':');
    long every;
    if (!colon || colon == env || !ParseCount(env, (size_t)(colon - env), &every) || colon[1] == 0) {
      fprintf(stderr, "SMW_SHOT_EVERY: expected N:DIR, got \"%s\"\n", env);
    } else {
      g_every.enabled = true;
      g_every.every = every;
      CopyPath(g_every.dir, colon + 1, strlen(colon + 1));
    }
  }
}

bool FrameDumpPending(void) {
  return (g_shot.enabled && g_drawn + 1 == g_shot.frame) ||
         (g_every.enabled && (g_drawn + 1) % g_every.every == 0);
}

bool FrameDumpOnDraw(const uint8_t *pixel_buffer, size_t pitch, int width, int height, int render_scale) {
  g_drawn++;
  if (getenv("SMW_SHOT_FULL")) {  // The whole buffer, not every render_scale-th pixel (spike 091).
    width *= render_scale;
    height *= render_scale;
    render_scale = 1;
  }
  if (g_shot.enabled && g_drawn == g_shot.frame) {
    WriteBmp(g_shot.path, pixel_buffer, pitch, width, height, render_scale);
    return g_shot.quit;  // ":quit": the caller exits with code 0 right after writing.
  }
  if (g_every.enabled && g_drawn % g_every.every == 0) {
    char path[kMaxPath + 32];
    snprintf(path, sizeof(path), "%s/frame_%06ld.bmp", g_every.dir, g_drawn);
    WriteBmp(path, pixel_buffer, pitch, width, height, render_scale);
  }
  return false;
}