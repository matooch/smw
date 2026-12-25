// See ow_flow.h. A cell is filled when it is queued, so it is never queued twice.
#include "ow_flow.h"
#include "ow_gen2.h"

enum { kRise = 64 };  // The furthest a level is looked for above the water that touches.

// Fills (x, y) for an opening and queues it, if the opening has cells left.
static bool Pour(OwFlow *f, const OwFlowWorld *w, int opening, int x, int y)
{
	OwFlowOpening *o = &f->opening[opening];
	if (!o->left || f->count == kFlowQueue || !w->fill(x, y))
		return false;
	f->cell[(f->head + f->count++) % kFlowQueue] = (OwFlowCell){x, (int16_t)y, (uint8_t)opening, 0};
	o->left--, o->queued++;
	return true;
}

void OwFlowOpen(OwFlow *f, const OwFlowWorld *w, int x, int y)
{
	static const int8_t kFrom[3][2] = {{0, -1}, {-1, 0}, {1, 0}};
	int level = y + 1;
	for (int i = 0; i < 3; i++) {
		int wx = x + kFrom[i][0], wy = y + kFrom[i][1];
		if (w->tile(wx, wy) != kMatWater)
			continue;
		for (int up = 0; up < kRise && w->tile(wx, wy - 1) == kMatWater; up++)
			wy--;
		if (wy < level)
			level = wy;
	}
	if (level > y || f->count > kFlowQueue - kFlowMost)
		return;
	for (int i = 0; i < kFlowOpenings; i++)
		if (!f->opening[i].used) {
			f->opening[i] = (OwFlowOpening){(int16_t)level, kFlowMost, 0, 1, 0};
			f->opening[i].used = Pour(f, w, i, x, y);
			return;
		}
}

void OwFlowStep(OwFlow *f, const OwFlowWorld *w)
{
	static const int8_t kTo[4][2] = {{0, 1}, {-1, 0}, {1, 0}, {0, -1}};  // Below, left, right, above.
	if (!f->count)
		return;
	OwFlowCell c = f->cell[f->head];
	f->head = (f->head + 1) % kFlowQueue, f->count--;
	OwFlowOpening *o = &f->opening[c.opening];
	o->queued--;
	for (int i = 0; i < 4; i++) {
		int x = c.x + kTo[i][0], y = c.y + kTo[i][1];
		if (y >= o->level && w->tile(x, y) == kMatAir)
			Pour(f, w, c.opening, x, y);
	}
	if (!o->queued)
		o->used = 0;
}
