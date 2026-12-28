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
		if (kFrom[i][0] && w->tile(wx, wy) == kMatDoor)  // An open door, one cell, is looked through.
			wx += kFrom[i][0];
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
		if (kTo[i][0] && w->tile(x, y) == kMatDoor)
			x += kTo[i][0];
		if (y < o->level)
			continue;
		int t = w->tile(x, y);
		if (t == kMatLava)
			w->harden(x, y);
		else if (OwFlowEmpty(t))
			Pour(f, w, c.opening, x, y);
	}
	if (!o->queued)
		o->used = 0;
}

static void Put(uint8_t *p, uint32_t v, int n)
{
	for (int i = 0; i < n; i++)
		p[i] = (uint8_t)(v >> 8 * i);
}

static uint32_t Get(const uint8_t *p, int n)
{
	uint32_t v = 0;
	for (int i = 0; i < n; i++)
		v |= (uint32_t)p[i] << 8 * i;
	return v;
}

size_t OwFlowPut(uint8_t *out, const OwFlow *f)
{
	uint8_t *p = out + 2;
	Put(out, f->count, 2);
	for (int i = 0; i < kFlowOpenings; i++, p += 7) {
		const OwFlowOpening *o = &f->opening[i];
		Put(p, (uint16_t)o->level, 2), Put(p + 2, o->left, 2), Put(p + 4, o->queued, 2), p[6] = o->used;
	}
	for (int i = 0; i < f->count; i++, p += 7) {
		const OwFlowCell *c = &f->cell[(f->head + i) % kFlowQueue];
		Put(p, (uint32_t)c->x, 4), Put(p + 4, (uint16_t)c->y, 2), p[6] = c->opening;
	}
	return p - out;
}

size_t OwFlowGet(OwFlow *f, const uint8_t *in, size_t n)
{
	size_t head = 2 + 7 * kFlowOpenings;
	if (n < head || Get(in, 2) > kFlowQueue || n < head + 7 * Get(in, 2))
		return 0;
	*f = (OwFlow){.count = (uint16_t)Get(in, 2)};
	const uint8_t *p = in + 2;
	int queued[kFlowOpenings] = {0};
	for (int i = 0; i < kFlowOpenings; i++, p += 7) {
		f->opening[i] = (OwFlowOpening){(int16_t)Get(p, 2), (uint16_t)Get(p + 2, 2), (uint16_t)Get(p + 4, 2), p[6], 0};
		if (p[6] > 1 || f->opening[i].left > kFlowMost)
			return 0;
	}
	for (int i = 0; i < f->count; i++, p += 7) {
		if (p[6] >= kFlowOpenings || !f->opening[p[6]].used)
			return 0;
		f->cell[i] = (OwFlowCell){(int32_t)Get(p, 4), (int16_t)Get(p + 4, 2), p[6], 0};
		queued[p[6]]++;
	}
	for (int i = 0; i < kFlowOpenings; i++)
		if (queued[i] != f->opening[i].queued)
			return 0;
	return head + 7 * (size_t)f->count;
}
