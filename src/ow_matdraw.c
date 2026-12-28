#include "ow_matdraw.h"
#include <stddef.h>

static const char *const k_packs[] = {
	"grass", "dirt", "stone", "sand", "gravel", "clay", "mud", "snow", "ice",
	"copper-ore", "iron-ore", "silver-ore", "gold-ore", "gem", "bedrock",
	"crafting-bench", "furnace", "brick", "glass", "coal", "wood", "nova-ore",
};
#define NPACK ((int)(sizeof k_packs / sizeof *k_packs))

#define N OW_BLEND_NATURAL
#define B OW_AUTO_BLOB47
// pack, body, autotile, blend, priority (blend.js: snow 124, dirt 80, sand 66, stone -50)
static const OwMatDraw k_air = { OW_PACK_NONE, 0, OW_AUTO_NONE, OW_BLEND_NONE, 0 };
static const OwMatDraw k_mat[16] = {
	{ OW_PACK_NONE, 0, OW_AUTO_NONE, OW_BLEND_NONE, 0 },
	{ 0, 2, B, N, 0 },    // grass (body dirt)
	{ 1, 2, B, N, 80 },   // dirt
	{ 2, 3, B, N, -50 },  // stone
	{ 3, 4, B, N, 66 },   // sand
	{ 4, 5, B, N, 0 },    // gravel
	{ 5, 6, B, N, 0 },    // clay
	{ 6, 7, B, N, 0 },    // mud
	{ 7, 8, B, N, 124 },  // snow
	{ 8, 9, B, N, 0 },    // ice
	{ 9, 3, B, N, 0 },    // copper ore (body stone)
	{ 10, 3, B, N, 0 },   // iron
	{ 11, 3, B, N, 0 },   // silver
	{ 12, 3, B, N, 0 },   // gold
	{ 13, 3, B, N, 0 },   // gem
	{ 14, 15, B, N, 0 },  // bedrock
};
#define C OW_BLEND_CONSTRUCTED
static const OwMatDraw k_item[4] = { // ids 24..27
	{ 15, 24, OW_AUTO_FIXED, C, 0 },
	{ 16, 25, OW_AUTO_FIXED, C, 0 },
	{ 17, 26, B, C, 0 },
	{ 18, 27, B, C, 0 },
};

static const OwMatDraw k_coal = { 19, 3, B, N, 0 }, k_wood = { 20, 23, B, C, 0 }, k_nova = { 21, 3, B, N, 0 };

const OwMatDraw *OwMatDrawOf(int id)
{
	if (id >= 0 && id < 16) return &k_mat[id];
	if (id >= 24 && id <= 27) return &k_item[id - 24];
	return id == 19 ? &k_coal : id == 23 ? &k_wood : id == 31 ? &k_nova : &k_air;
}

const char *OwMatPackName(int pack)
{
	return pack >= 0 && pack < NPACK ? k_packs[pack] : NULL;
}

int OwMatBodiesBlend(int a, int b)
{
	const OwMatDraw *x = OwMatDrawOf(a), *y = OwMatDrawOf(b);
	return x->blend == OW_BLEND_NATURAL && y->blend == OW_BLEND_NATURAL && x->body != y->body;
}

// shortcut: a table of "no skin" until G13 is answered; fill k_skin[biome][body] then.
int OwBiomeSkin(int biome, int body)
{
	(void)biome; (void)body;
	return OW_SKIN_NONE;
}
