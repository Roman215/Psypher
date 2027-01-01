#include "Simulation/MirrorFloors.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Support/RoundWalk.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** Her body's parts drawn in a view: those upright, and those upside down. */
	struct FDrawnBody
	{
		int32 Upright = 0, Turned = 0;
		/** The lowest of the upright ones' places, and the highest of the turned ones'. */
		float Foot = -100000.0f, Under = 100000.0f;
	};

	FDrawnBody BodyIn(const FRoundWalk& Walk, uint32 View, const FRefinedObject& Object)
	{
		FDrawnBody Drawn;
		for (const Presentation::FDisplayItem& Item : Walk.Frame.Views()[View].Items)
		{
			const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
			if (Sprite == nullptr || Sprite->Source.Sprite != Object.Sprite().Number)
			{
				continue;
			}
			const auto& Placed = Sprite->Source.Placed.Rows;
			if (0.0f < Placed[1][1])
			{
				++Drawn.Upright;
				Drawn.Foot = std::max(Drawn.Foot, Placed[3][1]);
			}
			else
			{
				++Drawn.Turned;
				Drawn.Under = std::min(Drawn.Under, Placed[3][1]);
			}
		}
		return Drawn;
	}

	const FStageEffect* RippleOf(const FRoundWalk& Walk, int32 Look, float X)
	{
		for (const std::shared_ptr<FStageEffect>& Effect : Walk.Objects().Effects().All())
		{
			if (Effect->Sprite().Animation == Look && !Effect->Ended() && Effect->Place[0] == X)
			{
				return Effect.get();
			}
		}
		return nullptr;
	}

	std::size_t CutsIn(const FRoundWalk& Walk, uint32 View, bool& bEndsWhole)
	{
		std::size_t Cuts = 0;
		for (const Presentation::FDisplayItem& Item : Walk.Frame.Views()[View].Items)
		{
			if (const auto* Cut = std::get_if<Presentation::FScissorItem>(&Item))
			{
				++Cuts;
				bEndsWhole = Cut->Kind == 0;
			}
		}
		return Cuts;
	}
}

TEST_CASE("A mirror floor shows a body as far under its surface as it stands over it, in its own colours", "[Reflections]")
{
	FMirrorFloorFields Ice;
	Ice.Color = {128, 255, 255, 255};
	Ice.FogColor = {0, 29, 45, 191};
	Ice.MirrorScaleY = 0.5f;
	const FStrikeBox Bounds{-40.0f, -300.0f, 60.0f, 0.0f, 0.0f};
	const FSeenSprite Seen{{10.0f, -100.0f}, {1.0f, 2.0f}, {255, 255, 255, 200}, {255, 255, 255, 0}};
	const FSeenSprite Still = ReflectInFloor(Ice, 20.0f, Bounds, Seen, 40);
	CHECK(Still.Place == std::array<float, 2>{10.0f, 80.0f});
	CHECK(Still.Scale == std::array<float, 2>{1.0f, 1.0f});
	CHECK(Still.Colour.R == 128);
	CHECK(Still.Colour.A == 200);
	CHECK(std::abs(Still.Fog.Red - 64) <= 1);
	CHECK(std::abs(Still.Fog.Alpha - 191) <= 1);

	// What is below the surface is cut from the reflection, and the body in the water at its surface.
	const auto Cut = ReflectionCut(Ice, -50.0f, Bounds), BodyCut = SurfaceCut(Ice, -50.0f, Bounds);
	REQUIRE(Cut);
	REQUIRE(BodyCut);
	CHECK(Cut->X == -90.0f);
	CHECK(Cut->Width == 200.0f);
	CHECK(Cut->Y == -50.0f);
	CHECK(Cut->Height == 150.0f);
	CHECK(BodyCut->Y == -300.0f);
	CHECK(BodyCut->Height == 251.0f);
	Ice.MainScissorOff = Ice.MirrorScissorOff = true;
	CHECK_FALSE(ReflectionCut(Ice, -50.0f, Bounds));
	CHECK_FALSE(SurfaceCut(Ice, -50.0f, Bounds));

	// On water it sways and draws together by its phase.
	FMirrorFloorFields Water;
	Water.Color = {255, 255, 255, 255};
	Water.Yuragi = 0.01f;
	Water.MirrorScaleY = 1.0f;
	const FSeenSprite Out = ReflectInFloor(Water, 20.0f, Bounds, Seen, 0), In = ReflectInFloor(Water, 20.0f, Bounds, Seen, 32);
	CHECK(Out.Place[0] == Catch::Approx(13.0f));
	CHECK(Out.Scale[0] == Catch::Approx(1.003f));
	CHECK(Out.Scale[1] == Catch::Approx(2.0f * (1.0f + 0.2f / 300.0f)));
	CHECK(Out.Place[1] == Catch::Approx(-100.0f + 120.0f + 120.0f * Out.Scale[1]));
	CHECK(In.Place[0] == Catch::Approx(10.0f - 3.0f * 0.01237f).margin(0.01));
	CHECK(In.Scale[0] == Catch::Approx(0.9013f).margin(0.001));
}

TEST_CASE("Endelphia's water shows who walks by it, cuts who wades in it and ripples about their feet",
	"[Reflections][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	constexpr int32 Endelphia = 7, Ripple = 0x191;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Cornelius, Endelphia, "MAPSTAGE03", "PORTAL02");
	const FStageCameraLayout& Stage = Walk.Scene->Layout();
	REQUIRE(Stage.WaterView);
	REQUIRE(Stage.Mirrors.size() == 1);
	const uint32 Water = *Stage.WaterView, Lane = Stage.CharacterView.value();
	REQUIRE(Water != Lane);
	Walk.Run(60);

	const FRefinedPlayer& Him = Walk.Player();
	const FDrawnBody Shown = BodyIn(Walk, Lane, Him), Mirrored = BodyIn(Walk, Water, Him);
	CHECK(0 < Shown.Upright);
	CHECK(Shown.Turned == 0);
	CHECK(Mirrored.Upright == 0);
	CHECK(Mirrored.Turned == Shown.Upright);
	const float Surface = Him.Body.Mirror.Height;
	CHECK(Mirrored.Under - Surface == Catch::Approx(Surface - Shown.Foot).epsilon(0.05).margin(1.0));
	bool bEndsWhole = false;
	CHECK(2 <= CutsIn(Walk, Water, bEndsWhole));
	CHECK(bEndsWhole);

	const FStageEffect* Feet = RippleOf(Walk, Ripple, Him.Body.Motion.Position[0]);
	REQUIRE(Feet != nullptr);
	const bool bWades = (Him.Body.Motion.ContactFlags & 32u) != 0;
	CHECK(Feet->Sprite().Colours[0].A == (bWades ? 255 : 0));
	CHECK((CutsIn(Walk, Lane, bEndsWhole) != 0) == bWades);
	CHECK(bEndsWhole);

	// While he plays nothing there is nothing to measure: the cut stays where he was last seen, and no one is shown.
	const auto Seen = Walk.Player().Reflection();
	REQUIRE(Seen);
	REQUIRE(Seen->Cut);
	Walk.Player().SpriteForDrawing().Animation = -1;
	const auto Unseen = Walk.Player().Reflection();
	REQUIRE(Unseen);
	REQUIRE(Unseen->Cut);
	CHECK(Unseen->Cut->X == Seen->Cut->X);
	CHECK(Unseen->Cut->Width == Seen->Cut->Width);
}

TEST_CASE("A stage without a mirror floor shows no one twice", "[Reflections][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 2);
	CHECK(Walk.Scene->Layout().Mirrors.empty());
	Walk.Run(30);
	CHECK_FALSE(Walk.Player().Reflection());
	CHECK(BodyIn(Walk, Walk.Scene->Layout().CharacterView.value(), Walk.Player()).Turned == 0);
}
