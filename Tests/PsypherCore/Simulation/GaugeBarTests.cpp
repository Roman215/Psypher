#include "Simulation/Interface/GaugeBar.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using Catch::Approx;

TEST_CASE("A gauge's bar moves toward its value, and waits before it goes down", "[Interface]")
{
	FGaugeBar Bar;
	Bar.Most = 200.0f;
	Bar.Shown = Bar.Target = Bar.LastTarget = 200.0f;
	REQUIRE(Bar.ShownShare() == 1.0f);

	// Gone down, it stands as it is for the frame that sees it and the twenty-eight after.
	Bar.Target = 100.0f;
	for (int32 Frame = 0; Frame < 29; ++Frame)
	{
		Bar.Step();
		REQUIRE(Bar.Shown == 200.0f);
	}
	// Then a hundredth of its span a frame, and two hundredths of what is left once that is less.
	Bar.Step();
	CHECK(Bar.Shown == Approx(198.0f));
	Bar.Shown = 150.0f;
	Bar.Step();
	CHECK(Bar.Shown == Approx(149.0f));
	// Never slower than a quarter of the first, and never past its value.
	Bar.Shown = 100.6f;
	Bar.Step();
	CHECK(Bar.Shown == Approx(100.1f));
	Bar.Step();
	CHECK(Bar.Shown == 100.0f);
	CHECK(Bar.ShownShare() == 0.5f);

	// Up it goes at once, as many times as fast as its pace says.
	Bar.Target = 200.0f;
	Bar.Pace = 3.0f;
	Bar.Step();
	CHECK(Bar.Shown == Approx(106.0f));

	// What is asked past its ends stays within them; a bar with no span is empty.
	Bar.Target = 999.0f;
	Bar.Step();
	CHECK(Bar.Target == 200.0f);
	CHECK(FGaugeBar{}.ShownShare() == 0.0f);
}
