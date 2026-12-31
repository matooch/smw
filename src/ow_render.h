#ifndef OW_RENDER_H
#define OW_RENDER_H
#include <stdbool.h>

struct Ppu;
// Called after the normal wide-layer setup. Returns true when BG1 needs the full foreground span.
bool OwRenderConfigure(struct Ppu *ppu);

// How far the picture's centre is from the simulated camera's, while a view that follows one player is drawn.
// margin: the rows that a zoomed-out view shows above a normal one.
extern int g_ow_view_dx, g_ow_view_dy, g_ow_view_margin;

#endif
