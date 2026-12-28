#ifndef OW_RENDER_H
#define OW_RENDER_H
#include <stdbool.h>

struct Ppu;
// Called after the normal wide-layer setup. Returns true when BG1 needs the full foreground span.
bool OwRenderConfigure(struct Ppu *ppu);

#endif
