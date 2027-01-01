#include "Presentation/RefinedViews.h"
#include "Presentation/StageLights.h"
#include "Simulation/Effects/LightTrail.h"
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
	constexpr uint32 ScreenView = 38, DarknessView = 42;

	FRefinedObjects& ObjectsOf(FPlay& Play) { return Play.Scene->Objects()->Objects(); }

	/** The shapes of a view that add to it: those of a picture, and those of none. */
	std::array<std::size_t, 2> Added(const FPlay& Play)
	{
		const uint32 View = Play.Scene->Layout().CharacterView.value();
		std::array<std::size_t, 2> Count{};
		for (const FDisplayItem& Item : Play.Frame.Views()[View].Items)
		{
			const auto* Shape = std::get_if<FShapeDrawItem>(&Item);
			if (Shape != nullptr && Shape->Blend == 1 && Shape->Vertices.size() == 4)
			{
				++Count[Shape->Texture ? 0 : 1];
			}
		}
		return Count;
	}
}

TEST_CASE("A trail of light follows what leads it and fades out", "[PhozonLights]")
{
	FStageCameraLayout Stage;
	FLightTrails Trails;
	const std::shared_ptr<FLightTrail> Trail = Trails.Make({255, 0, 255, 255}, 0.5f);
	// Moved before it has any point, it has none still.
	Trail->Lead({10.0f, 0.0f}, false, Stage, 0.0f);
	CHECK(Trail->Points().empty());
	Trail->Lead({0.0f, 0.0f}, true, Stage, 0.0f);
	Trail->Lead({30.0f, 40.0f}, true, Stage, 0.0f);
	REQUIRE(Trail->Points().size() == 2);
	CHECK(Trail->Points()[1].Colour == FLightTrail::FColour{255, 0, 255, 0xB4});
	// Both ends of one stretch stand across it.
	for (const FLightTrail::FPoint& Point : Trail->Points())
	{
		CHECK(std::fabs(Point.Side[0] - 0.8f) < 1.0e-6f);
		CHECK(std::fabs(Point.Side[1] + 0.6f) < 1.0e-6f);
	}
	// The last moved turns them; where two stretches meet, the way across lies between theirs.
	Trail->Lead({50.0f, 0.0f}, false, Stage, 0.0f);
	REQUIRE(Trail->Points().size() == 2);
	CHECK(Trail->Points()[0].Side == std::array<float, 2>{0.0f, -1.0f});
	Trail->Lead({50.0f, 50.0f}, true, Stage, 0.0f);
	CHECK(std::fabs(Trail->Points()[1].Side[0] - std::sqrt(0.5f)) < 1.0e-6f);
	CHECK(std::fabs(Trail->Points()[1].Side[1] + std::sqrt(0.5f)) < 1.0e-6f);

	// A pause holds it as it is; else its points keep their share a frame, those of 180 gone after eight halvings.
	Trails.FinalPass(Stage, true);
	CHECK(Trail->Points()[0].Colour[3] == 0xB4);
	Trails.FinalPass(Stage, false);
	CHECK(Trail->Points()[0].Colour[3] == 0x5A);
	for (int32 Frame = 0; Frame < 6; ++Frame)
	{
		Trails.FinalPass(Stage, false);
		CHECK(!Trail->Ended());
	}
	Trails.FinalPass(Stage, false);
	CHECK(Trail->Ended());
	CHECK(Trails.Count() == 0);

	// Thirty-two points at most, the oldest given up; a led one is made anew once dark, and gone with its leader.
	{
		FLedTrail Led{{1, 2, 3, 255}, 0.9f};
		for (int32 Point = 0; Point < 40; ++Point)
		{
			Led.In(Trails).Lead({static_cast<float>(Point), 0.0f}, true, Stage, 0.0f);
		}
		CHECK(Trails.Count() == 1);
		CHECK(Led.In(Trails).Points().size() == 32);
		CHECK(Led.In(Trails).Points().front().Place[0] == 8.0f);
		Led.In(Trails).End();
		CHECK(Led.In(Trails).Points().empty());
	}
	Trails.FinalPass(Stage, false);
	CHECK(Trails.Count() == 0);
}

TEST_CASE("Phozons glow and trail light, and bend the picture where they are taken", "[PhozonLights][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, AtTheRest);
	Play.Run(30);
	const std::array<std::size_t, 2> Before = Added(Play);
	FRefinedObjects& Objects = ObjectsOf(Play);
	const std::size_t Trails = Objects.Trails().Count();
	const std::array<float, 2> Her = Play.Player().Body.Motion.Position;
	FPhozon* Phozon = Objects.Phozons().Take(EPhozonOwner::Enemy, false);
	REQUIRE(Phozon != nullptr);
	Phozon->Place = {Her[0] + 60.0f, Her[1] - 120.0f};
	Phozon->Speed = {4.0f, 0.0f};
	Phozon->AbsorbWait = 1000;
	Play.Run(12);
	CHECK(Objects.Trails().Count() == Trails + 1);
	REQUIRE(Phozon->Trail);
	CHECK(Phozon->Trail->Points().size() == 6);
	const std::array<std::size_t, 2> With = Added(Play);
	CHECK(With[0] == Before[0] + 1);
	// Five stretches of two quads and two more within the newest of them, and the ends'.
	CHECK(With[1] >= Before[1] + 13);

	// Taken, its trail fades out without it, and a sparkle bends the picture a while.
	const auto Passes = [&Play]
	{
		return std::ranges::count_if(Play.Frame.Views()[ScreenView].Items, [](const FDisplayItem& Item)
		{
			return std::holds_alternative<FScreenPassItem>(Item);
		});
	};
	CHECK(Passes() == 0);
	REQUIRE(Objects.Sparkles().Request(Phozon->Place));
	Phozon->Life = 1;
	Play.Run(1);
	CHECK(Objects.Trails().Count() == Trails + 1);
	REQUIRE(Passes() == 2);
	const auto& Items = Play.Frame.Views()[ScreenView].Items;
	const auto Take = std::ranges::find_if(Items, [](const FDisplayItem& Item) { return std::holds_alternative<FScreenPassItem>(Item); });
	CHECK(std::get<FScreenPassItem>(*Take).Pass == FScreenPassItem::EPass::Take);
	const auto* Ring = std::get_if<FShapeDrawItem>(&*std::next(Take));
	REQUIRE(Ring != nullptr);
	CHECK(Ring->Texture == ScreenPicture);
	REQUIRE(Ring->Vertices.size() == 26);
	// Its rim is drawn from further out than it lies.
	const FShapeVertex& Middle = Ring->Vertices[0];
	const FShapeVertex& Rim = Ring->Vertices[1];
	CHECK(std::fabs(Rim.Texel[0] - Middle.Texel[0]) > 1.05f * std::fabs(Rim.Position[0] - Middle.Position[0]));
	CHECK(std::get<FScreenPassItem>(*std::next(Take, 2)).Pass == FScreenPassItem::EPass::GiveBack);
	Play.Run(60);
	CHECK(Passes() == 0);
	CHECK(Objects.Trails().Count() == Trails);
	CHECK(Added(Play) == Before);
}

TEST_CASE("A dark stage is dark but about what lights it", "[PhozonLights][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, AtTheRest);
	Play.Run(2);
	CHECK(Play.Frame.Views()[DarknessView].Items.empty());
	FRefinedObjects& Objects = ObjectsOf(Play);
	Objects.Settings.bDarkStage = true;
	Play.Run(30);
	const auto& Items = Play.Frame.Views()[DarknessView].Items;
	REQUIRE(Items.size() == 22);
	CHECK(std::get<FScreenPassItem>(Items[0]).Pass == FScreenPassItem::EPass::Take);
	const FScreenPassItem& Back = std::get<FScreenPassItem>(Items[1]);
	REQUIRE(Back.ToneCurves);
	CHECK((*Back.ToneCurves)[0].Channels == 7);
	CHECK((*Back.ToneCurves)[0].Points[0][0] == 37);
	// She lights it about her: the darkest of the strips' corners is far from her, the clearest beside her.
	uint8 Darkest = 0, Clearest = 255;
	for (std::size_t Index = 2; Index < Items.size(); ++Index)
	{
		const FShapeDrawItem& Strip = std::get<FShapeDrawItem>(Items[Index]);
		REQUIRE(Strip.Vertices.size() == 72);
		for (const FShapeVertex& Vertex : Strip.Vertices)
		{
			Darkest = std::max(Darkest, Vertex.Colour[3]);
			Clearest = std::min(Clearest, Vertex.Colour[3]);
		}
	}
	CHECK(Darkest > 230);
	CHECK(Clearest < 140);

	// On its own: it gathers by itself, and clears where a light without darkness stands, its colour by its alpha.
	FStageLights Darkness;
	FDisplayList Views;
	SetupRefinedViews(Views);
	const uint32 View = Play.Scene->Layout().CharacterView.value();
	Views.Settings[View].Pixels = Views.Settings[DarknessView].Pixels;
	Darkness.Step(Views, View, Objects, {});
	CHECK(Darkness.At(40, 16)[3] == 250);
	const FStageLight Clear{{Objects.NearerTheView(0.0f), 0.0f}, 150.0f, 100000.0f, {255, 255, 255, 0}};
	Darkness.Step(Views, View, Objects, std::array{Clear});
	CHECK(Darkness.At(42, 16)[3] < 80);
	CHECK(Darkness.At(42, 16)[0] == 0);
	CHECK(Darkness.At(60, 16)[3] == 250);
	const FStageLight Red{{0.0f, 0.0f}, 150.0f, 100000.0f, {255, 0, 0, 255}};
	Darkness.Step(Views, View, Objects, std::array{Red});
	CHECK(Darkness.At(42, 16)[0] > 150);
	CHECK(Darkness.At(42, 16)[1] == 0);
}
