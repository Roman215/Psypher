#include "Simulation/Objects/RefinedObjects.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>

using namespace Psypher;
using namespace Psypher::Tests;
using namespace Psypher::Presentation;

namespace
{
	constexpr float AtTheRest = 900.0f;

	/** What is drawn into the stage's target, between its two switches. */
	struct FTarget
	{
		std::size_t Figures = 0, Rounds = 0;
		uint8 Strongest = 0;
		bool bClosed = false;
	};

	FTarget TargetOf(const FDisplayFrame& Frame)
	{
		FTarget Target;
		bool bOpen = false;
		for (const FDisplayItem& Item : Frame.Views()[0].Items)
		{
			if (const auto* Switch = std::get_if<ERenderTarget>(&Item))
			{
				Target.bClosed = bOpen && *Switch == ERenderTarget::Frame;
				bOpen = *Switch == ERenderTarget::Stage;
			}
			else if (const auto* Sprite = std::get_if<FSpriteDrawItem>(&Item); Sprite != nullptr && bOpen)
			{
				// White whatever its picture, so only its outline shows.
				CHECK(Sprite->FogBlend == 255);
				++Target.Figures;
				Target.Strongest = std::max(Target.Strongest, Sprite->Colour[3]);
			}
			else if (const auto* Shape = std::get_if<FShapeDrawItem>(&Item); Shape != nullptr && bOpen && Shape->Texture)
			{
				++Target.Rounds;
				Target.Strongest = std::max(Target.Strongest, Shape->Vertices[0].Colour[3]);
			}
		}
		return Target;
	}

	/** The bands that lay the target over the stage's floors. */
	std::size_t Bands(const FPlay& Play)
	{
		const uint32 View = Play.Scene->Layout().CharacterView.value();
		return static_cast<std::size_t>(std::ranges::count_if(Play.Frame.Views()[View].Items, [](const FDisplayItem& Item)
		{
			const auto* Shape = std::get_if<FShapeDrawItem>(&Item);
			return Shape != nullptr && Shape->Texture == StagePicture && Shape->Blend == 2;
		}));
	}
}

TEST_CASE("A body's shadow comes over some frames and is laid on the floors under it", "[BodyShadows][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, AtTheRest);
	FRefinedPlayer& Her = Play.Player();
	const std::optional<FCastShadow> First = Her.CastShadow();
	REQUIRE(First);
	CHECK(First->Alpha < 64);
	CHECK(Bands(Play) > 0);
	Play.Run(30);
	const std::optional<FCastShadow> Whole = Her.CastShadow();
	REQUIRE(Whole);
	CHECK(Whole->Alpha == 255);
	CHECK(Whole->Figure->Animation == Her.SpriteForDrawing().Animation);
	const FTarget Target = TargetOf(Play.Frame);
	CHECK(Target.bClosed);
	CHECK(Target.Strongest == 255);
	const bool bRound = Whole->Floor->ShadowType == 1;
	CHECK((bRound ? Target.Rounds : Target.Figures) > 0);

	// Hidden, she has none, and what else stands here keeps its own.
	const std::size_t Cast = Target.Figures + Target.Rounds;
	const auto& Bodies = Play.Scene->Objects()->Objects().Objects();
	CHECK(static_cast<std::size_t>(std::ranges::count_if(Bodies, [](FRefinedObject* Each) { return Each->CastShadow().has_value(); })) <= Cast);
}

TEST_CASE("A shadow goes with its body's way and turn, higher over the floor no farther than it may", "[BodyShadows][GameData]")
{
	const auto Release = EReleaseId::PlayStation4Europe;
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, AtTheRest);
	FRefinedPlayer& Her = Play.Player();
	Play.Run(30);
	const float Floor = Her.Body.Motion.Position[1];
	Play.Run(12, {ELogicalInput::Jump});
	REQUIRE(Her.Body.Motion.Position[1] < Floor - 40.0f);
	const std::optional<FCastShadow> Aloft = Her.CastShadow();
	REQUIRE(Aloft);
	CHECK(Aloft->Floor->Position[1] == Floor);
	CHECK(Aloft->Place[1] == Her.Body.Motion.Position[1]);
	CHECK(Aloft->Facing == 1.0f);
}
