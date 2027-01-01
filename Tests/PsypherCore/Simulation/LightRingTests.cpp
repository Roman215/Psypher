#include "Simulation/Effects/LightRing.h"

#include "Presentation/DisplayList.h"
#include "Simulation/Random/MersenneTwister.h"
#include "Simulation/StageCamera.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Psypher;

TEST_CASE("A ring of light spreads as it fades, or closes on its place, and goes", "[Simulation][Effects]")
{
	const FStageCameraLayout Stage;
	FStageEffectSerials Serials;
	Simulation::FMersenneTwister Random;
	FStageEffects Effects(Serials, Stage, Random);

	struct FSeen
	{
		float Reach = 0.0f;
		uint8 Strength = 0;
	};
	// How far each of its frames reaches from its place, and how strong it is at the most.
	const auto Frames = [&](FLightRing::EWay Way)
	{
		FLightRing& Ring = Effects.MakeOf<FLightRing>(StageEffectKind::LightRing, Way);
		Ring.Place = {300.0f, -200.0f};
		std::vector<FSeen> Seen;
		while (Effects.Live(StageEffectKind::LightRing) != 0 && Seen.size() < 200)
		{
			Presentation::FDisplayList List;
			Ring.DrawShapes(List);
			FSeen& Frame = Seen.emplace_back();
			int32 Bands = 0;
			const Presentation::FDisplayFrame Finished = List.FinishFrame();
			for (const Presentation::FDisplayView& View : Finished.Views())
			{
				for (const Presentation::FDisplayItem& Item : View.Items)
				{
					const auto* Band = std::get_if<Presentation::FShapeDrawItem>(&Item);
					REQUIRE(Band != nullptr);
					CHECK(Band->World.Rows[3][0] == 300.0f);
					CHECK(Band->World.Rows[3][1] == -200.0f);
					++Bands;
					for (const Presentation::FShapeVertex& Vertex : Band->Vertices)
					{
						Frame.Reach = std::max(Frame.Reach, std::hypot(Vertex.Position[0], Vertex.Position[1]));
						Frame.Strength = std::max(Frame.Strength, Vertex.Colour[3]);
					}
				}
			}
			CHECK(Bands == 2);
			Effects.ThirdPass();
			Effects.Collect();
		}
		return Seen;
	};

	const std::vector<FSeen> Spreads = Frames(FLightRing::EWay::Spreading);
	REQUIRE(60 <= Spreads.size());
	CHECK(Spreads.size() <= 62);
	CHECK(Spreads.front().Strength == 0x80);
	CHECK(Spreads.back().Strength < 8);
	CHECK(std::ranges::is_sorted(Spreads, {}, &FSeen::Reach));
	CHECK(std::fabs(Spreads[30].Reach - Spreads[29].Reach - 32.0f) < 0.1f);

	const std::vector<FSeen> Closes = Frames(FLightRing::EWay::Closing);
	REQUIRE(15 <= Closes.size());
	CHECK(Closes.size() <= 17);
	CHECK(std::ranges::is_sorted(Closes, std::ranges::greater{}, &FSeen::Reach));
	CHECK(std::fabs(Closes[9].Reach - Closes[10].Reach - 64.0f) < 0.1f);
	CHECK(Closes.front().Strength == Closes.back().Strength);
}
