#include "Simulation/StepClock.h"

#include <catch_amalgamated.hpp>

using Psypher::int32;
using Psypher::Simulation::FStepClock;

namespace
{
	int32 StepsOver(FStepClock& Clock, int32 Frames, double Seconds)
	{
		int32 Steps = 0;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Steps += Clock.Pass(Seconds);
		}
		return Steps;
	}
}

TEST_CASE("The game keeps its pace whatever the display's", "[Simulation]")
{
	for (const double Rate : {30.0, 59.94, 60.0, 144.0, 240.0})
	{
		FStepClock Clock;
		const int32 Steps = StepsOver(Clock, static_cast<int32>(Rate * 100.0), 1.0 / Rate);
		CHECK(5992 <= Steps);
		CHECK(Steps <= 5996);
	}
}

TEST_CASE("Only a display faster than the steps has anything to show between them", "[Simulation][Motion]")
{
	FStepClock Clock;
	const auto Outpaced = [&Clock](double Rate)
	{
		StepsOver(Clock, 300, 1.0 / Rate);
		return Clock.IsOutpaced();
	};
	CHECK_FALSE(Outpaced(60.0));
	CHECK(Outpaced(75.0));
	CHECK(Outpaced(240.0));
	CHECK_FALSE(Outpaced(60.0));
	CHECK_FALSE(Outpaced(30.0));

	FStepClock Fast;
	Fast.Pass(0.0);
	CHECK(Fast.Pass(0.25 / 59.94) == 0);
	CHECK(Fast.Part() == Catch::Approx(0.25f).margin(0.001));
	CHECK(Fast.Pass(0.5 / 59.94) == 0);
	CHECK(Fast.Part() == Catch::Approx(0.75f).margin(0.001));
	CHECK(Fast.Pass(0.5 / 59.94) == 1);
	CHECK(Fast.Part() == Catch::Approx(0.25f).margin(0.001));
}

TEST_CASE("A long frame plays a few steps and is then forgotten", "[Simulation]")
{
	FStepClock Clock;
	CHECK(Clock.Pass(0.0) == 1);
	CHECK(Clock.Pass(2.0) == FStepClock::MostSteps);
	CHECK(Clock.Pass(0.001) == 0);
}

TEST_CASE("The frame after a loading plays one step, however long it took", "[Simulation]")
{
	FStepClock Clock;
	Clock.Pass(0.0);
	Clock.Pass(0.01);
	Clock.Restart();
	CHECK(Clock.Pass(3.0) == 1);
	CHECK(Clock.Pass(0.01) == 0);
	CHECK(Clock.Pass(0.01) == 1);
}
