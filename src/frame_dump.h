#ifndef FRAME_DUMP_H
#define FRAME_DUMP_H

// Frame dump tool (ticket 013). SMW_SHOT=FRAME:PATH[:quit] writes drawn frame FRAME
// (counted from 1) to PATH as a 24-bit BMP and, with the :quit suffix, exits with
// code 0 right after writing. SMW_SHOT_EVERY=N:DIR writes DIR/frame_NNNNNN.bmp
// every N drawn frames. The env vars are read once by FrameDumpInit; unset means
// nothing changes. Plain C only: no SDL, no ROM, no new dependencies.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Reads SMW_SHOT and SMW_SHOT_EVERY once. Call before the main loop.
void FrameDumpInit(void);
bool FrameDumpPending(void);

// Counts one drawn frame. pixel_buffer holds the ARGB8888 (0x00RRGGBB) buffer the
// port overlays were drawn into; the native-size area is width x height sampled
// every render_scale pixels. Writes the dump when this frame was requested and
// returns true when the game should exit with code 0 (SMW_SHOT ...:quit).
bool FrameDumpOnDraw(const uint8_t *pixel_buffer, size_t pitch, int width, int height, int render_scale);

#endif  // FRAME_DUMP_H