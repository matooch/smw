// Ticket 108: day/night + depth tint values, ramps and the depth factor. Pure; no game headers.
// (No top-level commas: TEST_MAIN is a function-like macro, so each statement stands alone.)
#include "test.h"
#include "ow_tint.h"

TEST_MAIN(
	CHECK(OwLightFalloff(8, 0, kOwLampRadius) > 0 && !OwLightFalloff(10, 0, kOwLampRadius));
	CHECK(OwLightStrength(0, 0) == 256 && !OwLightStrength(7, 0));
	CHECK(OwLightStrength(3, -4) == OwLightStrength(-4, 3));
	CHECK(OwLightStrength(2, 0) > OwLightStrength(5, 0));
	OwTint deep = OwTintFor(65, 50);
	CHECK(OwLitTint(deep, 256).r == 256 && OwLitTint(deep, 0).b == deep.b);
	// Day equals unchanged: every day phase on (or above) the surface is 256 everywhere.
	for (int p = 0; p < 50; p++) {
		OwTint t = OwTintFor(p, 0);
		CHECK(t.r == 256 && t.g == 256 && t.b == 256);
	}
	// Out-of-range phases clamp to the day tint rather than wrapping.
	CHECK(OwTintFor(-5, 0).r == 256 && OwTintFor(200, 0).r == 256);
	// Night is darker than day, and bluer: less red than green, less green than blue.
	OwTint night = OwTintFor(70, 0);
	CHECK(night.r < 256 && night.g < 256 && night.b < 256);
	CHECK(night.r < night.g && night.g < night.b);
	CHECK(night.r == 120 && night.g == 130 && night.b == 190);
	// Dusk ramps down from day to night, monotonically per channel, and reaches night.
	int pr = 256;
	int pg = 256;
	int pb = 256;
	for (int p = 50; p < 60; p++) {
		OwTint t = OwTintFor(p, 0);
		CHECK(t.r <= pr && t.g <= pg && t.b <= pb);
		CHECK(t.r < 256 && t.g < 256 && t.b < 256);  // Strictly darker than day from the first dusk step.
		pr = t.r;
		pg = t.g;
		pb = t.b;
	}
	CHECK(pr == night.r && pg == night.g && pb == night.b);
	// Night holds, then dawn ramps back up to day, monotonically per channel.
	for (int p = 60; p < 90; p++) {
		OwTint t = OwTintFor(p, 0);
		CHECK(t.r == night.r && t.g == night.g && t.b == night.b);
	}
	pr = night.r;
	pg = night.g;
	pb = night.b;
	for (int p = 90; p <= 99; p++) {
		OwTint t = OwTintFor(p, 0);
		CHECK(t.r >= pr && t.g >= pg && t.b >= pb);
		if (p < 99)
			CHECK(t.r > pr && t.g > pg && t.b > pb);  // Strictly lighter until the last step.
		pr = t.r;
		pg = t.g;
		pb = t.b;
	}
	CHECK(pr == 256 && pg == 256 && pb == 256);  // Dawn ends exactly at day.
	// Depth: unchanged down to 8 rows below the surface.
	for (int d = -10; d <= 8; d++) {
		OwTint t = OwTintFor(20, d);
		CHECK(t.r == 256 && t.g == 256 && t.b == 256);
	}
	// The depth factor falls to about 0.6 at 40 rows and stays there: day 256 * 154 >> 8 = 154.
	OwTint deep40 = OwTintFor(20, 40);
	OwTint deeper = OwTintFor(20, 100);
	CHECK(deep40.r == 154 && deep40.g == 154 && deep40.b == 154);
	CHECK(deeper.r == deep40.r && deeper.g == deep40.g && deeper.b == deep40.b);
	// Between 8 and 40 rows the factor falls monotonically, and the night tint dims with depth too.
	int dr = 256;
	int dg = 256;
	int db = 256;
	for (int d = 8; d <= 60; d++) {
		OwTint t = OwTintFor(70, d);
		CHECK(t.r <= dr && t.g <= dg && t.b <= db);
		dr = t.r;
		dg = t.g;
		db = t.b;
	}
	CHECK(dr == (120 * 154 >> 8));  // Night red at the deepest: 120 * 0.6, integer.
	CHECK(OwTintFor(70, 40).r == (120 * 154 >> 8) && OwTintFor(70, 40).b == (190 * 154 >> 8));
)