#include "Simulation/Objects/StageExits.h"
#include "Simulation/StageCamera.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;

TEST_CASE("The exits she is at are the original's by where she stands", "[Simulation]")
{
	FOutcome Out;
	int32 Places = 0, At = 0;
	for (const bool bLoop : {false, true})
	{
		FStageCameraLayout Stage;
		Stage.Loop = bLoop;
		Stage.StageWidth = 800.0f;
		Stage.StageReach = 400.0f;
		FPortalFields Portal;
		Portal.CheckPos = {300.0f, 240.0f};
		Portal.Param0 = 80.0f;
		for (const int32 Kind : {-1, 0, 1, 2, 3, 4, 5})
		{
			Portal.PortalType = static_cast<decltype(Portal.PortalType)>(Kind);
			for (const float Across : {-700.0f, -650.0f, -150.0625f, -150.0f, -80.0f, -40.5f, 0.0f, 40.0f, 40.5f, 80.0f,
				149.9375f, 150.0f, 150.0625f, 650.0f, 700.0f})
			{
				for (const float Down : {-200.0f, -150.0625f, -150.0f, -60.0f, -0.0625f, 0.0f, 50.0f, 100.0f, 100.0625f, 400.0f})
				{
					const bool bAt = FStageExits::Near(Portal, Stage, {300.0f + Across, 240.0f + Down});
					Out.U8(bAt ? 1 : 0);
					At += bAt ? 1 : 0;
					++Places;
				}
			}
		}
	}
	CHECK(Places == 2100);
	CHECK(At == 456);
	CHECK(Out.Digest() == "b5a647901bf98357");
}
