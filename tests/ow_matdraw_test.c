#include "test.h"
#include "ow_matdraw.h"
#include <string.h>

// Hard-coded copy of registry.json (id -> folder); NULL = no pack.
static const struct { int id; const char *folder; } k_reg[] = {
	{0,0},{1,"grass"},{2,"dirt"},{3,"stone"},{4,"sand"},{5,"gravel"},{6,"clay"},{7,"mud"},{8,"snow"},{9,"ice"},
	{10,"copper-ore"},{11,"iron-ore"},{12,"silver-ore"},{13,"gold-ore"},{14,"gem"},{15,"bedrock"},
	{19,"coal"},{23,"wood"},{31,"nova-ore"},
	{24,"crafting-bench"},{25,"furnace"},{26,"brick"},{27,"glass"},
};
// grass->dirt, ores -> stone, else self.
static int family(int i) { return i == 1 ? 2 : (i >= 10 && i <= 14) || i == 19 || i == 31 ? 3 : i; }
static int natural(int i) { return (i > 0 && i <= 15) || i == 19 || i == 31; }

int main(void)
{
	{
		size_t i;
		for (i = 0; i < sizeof k_reg / sizeof *k_reg; ++i) {
			int id = k_reg[i].id;
			const OwMatDraw *d = OwMatDrawOf(id);
			const char *n = OwMatPackName(d->pack);
			CHECK(k_reg[i].folder ? (n && !strcmp(n, k_reg[i].folder)) : (!n && d->pack == OW_PACK_NONE));
			CHECK(d->body == family(id));
			CHECK((id == 0) == (d->autotile == OW_AUTO_NONE));
			CHECK((id == 24 || id == 25) == (d->autotile == OW_AUTO_FIXED));
			CHECK(d->blend == (id == 0 ? OW_BLEND_NONE : natural(id) ? OW_BLEND_NATURAL : OW_BLEND_CONSTRUCTED));
			CHECK(d->priority == (id == 8 ? 124 : id == 2 ? 80 : id == 4 ? 66 : id == 3 ? -50 : 0));
		}
	}
	{
		int a, b;
		for (a = 0; a < 28; ++a)
			for (b = 0; b < 28; ++b) {
				int nat = natural(a) && natural(b);
				CHECK(OwMatBodiesBlend(a, b) == (nat && family(a) != family(b)));
			}
		CHECK(!OwMatBodiesBlend(1, 2));   // grass/dirt share a body
		CHECK(!OwMatBodiesBlend(3, 12));  // stone/silver ore
		CHECK(OwMatBodiesBlend(2, 3));
		CHECK(OwMatBodiesBlend(3, 15) && !OwMatBodiesBlend(3, 23));  // Built things and wood keep straight edges.
	}
	{
		int ids[] = { -1, 16, 22, 28, 1000 }, i;
		for (i = 0; i < 5; ++i) {
			const OwMatDraw *d = OwMatDrawOf(ids[i]);
			CHECK(d && d->pack == OW_PACK_NONE && d->autotile == OW_AUTO_NONE && d->blend == OW_BLEND_NONE);
			CHECK(!OwMatBodiesBlend(ids[i], 3));
		}
		CHECK(OwBiomeSkin(0, 2) == OW_SKIN_NONE && OwBiomeSkin(7, 3) == OW_SKIN_NONE);
	}
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
