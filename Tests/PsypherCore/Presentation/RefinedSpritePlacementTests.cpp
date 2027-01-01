#include "Presentation/RefinedSpritePlacement.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/Sprite.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("Refined sprite and shadow placement matches the original matrices", "[Presentation]")
{
	Simulation::FMatrix44 StageView;
	StageView.Rows = {{{0.75f, -0.25f, 0.125f, 0}, {0.5f, 1.25f, 0.25f, 0},
		{-0.125f, 0.5f, 1, 0}, {31, -42, -2, 1}}};
	constexpr std::array RenderScales{0.5f, 1.0f, 0.75f};
	Tests::FOutcome Outcome;
	for (int32 I = 0; I < 48; ++I)
	{
		using namespace Simulation::SpriteFlags;
		const uint32 Flags = ((I & 1) ? MirrorX : 0) | ((I & 2) ? MirrorY : 0) | ((I & 4) ? ReverseX : 0);
		const float N = static_cast<float>(I);
		FRefinedSpritePlacement Placement;
		Placement.Position = {N - 20, 7 * N - 40};
		Placement.Offset = {0.25f, -1.5f};
		Placement.Rotation = {I % 3 ? 0.03125f * N : 0, I % 4 ? -0.0625f * N : 0, I % 5 ? 0.125f * N : 0};
		Placement.Scale = {1.25f, -0.75f};
		Placement.Shear = {I % 3 ? 1.0f : 0.25f, I % 4 ? 1.0f : -0.5f};
		std::optional<FShadowHeightLimit> Limit;
		if (I % 2 == 0)
		{
			Limit = FShadowHeightLimit{192.5f, 70.0f, 200.0f};
		}
		for (const auto& Matrix : {RefinedSpriteMatrix(Placement, Flags),
			RefinedSpriteShadowMatrix(Placement, Flags, StageView, RenderScales[I % 3], Limit)})
		{
			for (const auto& Row : Matrix.Rows)
			{
				for (float Value : Row)
				{
					Outcome.U32(Simulation::FloatBits(Value));
				}
			}
		}
	}
	// Complete matrices from the original's sprite and shadow routines.
	CHECK(Outcome.Digest() == "4ae854e83f80728d");
}
