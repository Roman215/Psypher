#include "Presentation/Classic/ClassicShow.h"
#include "Support/ClassicBook.h"
#include "Support/StagePlay.h"

#include <algorithm>
#include <cmath>
#include <optional>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	constexpr std::string_view OfRefined = "GUI/HD_Interface.ftx", OfClassic = "INTERFACE.FTX";
	/** Refined's views: the still picture's over the numbers of bodies, the stage, and the picture's gauges. */
	constexpr std::size_t StillView = 45, StageView = 46, PictureView = 49;

	/** The sprites of a view that are drawn from one of the scene's pictures; and its shapes. */
	std::size_t DrawnFrom(const FDisplayFrame& Frame, std::size_t View, const FScenePictures& Pictures, std::string_view File)
	{
		return static_cast<std::size_t>(std::ranges::count_if(Frame.Views()[View].Items, [&](const FDisplayItem& Item)
		{
			const auto* const Sprite = std::get_if<FSpriteDrawItem>(&Item);
			return Sprite != nullptr && Pictures.Paths[Sprite->Picture].ends_with(File);
		}));
	}
	std::size_t Shapes(const FDisplayFrame& Frame, std::size_t View)
	{
		return static_cast<std::size_t>(std::ranges::count_if(Frame.Views()[View].Items,
			[](const FDisplayItem& Item) { return std::holds_alternative<FShapeDrawItem>(Item); }));
	}

	/** A battle of bears in Refined. */
	FPlay AtBears(const FFoundRelease& Found, EReleaseId Release, EStyle Interface)
	{
		FStageRound Round;
		Round.Character = PlayerCharacter::Gwendolyn;
		Round.Number = 2;
		Round.Options.Port.Style = EStylePreset::Custom;
		Round.Options.Port.CustomInterface = Interface;
		return FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	}

	/** She goes for the nearest of the bears and strikes. */
	void Fight(FPlay& Play, int32 Frames)
	{
		constexpr float Reach = 90.0f;
		constexpr int32 Between = 12;
		const FRefinedPlayer& Player = Play.Player();
		for (int32 Passed = 0; Passed < Frames; ++Passed)
		{
			std::optional<float> Nearest;
			for (const FRefinedObject* const Body : Player.Objects->Objects())
			{
				if (!Body->IsEnemy() || !Body->Appeared() || Body->HitPoints == 0) { continue; }
				const float Way = Player.Objects->NearerTheView(Body->Body.Motion.Position[0]) - Player.Objects->NearerTheView(Player.Body.Motion.Position[0]);
				if (!Nearest || std::abs(Way) < std::abs(*Nearest)) { Nearest = Way; }
			}
			if (Nearest && Reach < std::abs(*Nearest)) { Play.Run(1, {*Nearest < 0.0f ? ELogicalInput::Left : ELogicalInput::Right}); }
			else if (Nearest && Player.Objects->FrameCount() % Between == 0) { Play.Run(1, {ELogicalInput::Square}); }
			else { Play.Run(1); }
		}
	}
}

TEST_CASE("Classic's gauges tell of a Refined fight in the place of its own, and give it back", "[Games][Interface][Style][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = AtBears(Found, Release, EStyle::Refined);
	const auto From = [&Play](std::size_t View, std::string_view File) { return DrawnFrom(Play.Frame, View, Play.Scene->Pictures(), File); };
	Play.Run(200);
	Play.Player().HitPoints = Play.Player().MostHitPoints() / 2;
	Play.Run(60);
	const std::size_t Own = From(PictureView, OfRefined), OnStage = From(StageView, OfRefined), OfShapes = Shapes(Play.Frame, StageView);
	REQUIRE(Own != 0);
	REQUIRE(OnStage != 0);
	CHECK(From(PictureView, OfClassic) == 0);
	CHECK(From(StillView, OfClassic) == 0);

	Play.Scene->Objects()->Settings().Options.Port.CustomInterface = EStyle::Classic;
	Play.Run(1);
	CHECK(8 < From(PictureView, OfClassic));
	// The radar and what else has no part in it stay.
	CHECK(From(PictureView, OfRefined) != 0);
	CHECK(From(PictureView, OfRefined) < Own);
	CHECK(From(StageView, OfRefined) < OnStage);
	// Hers has two bars, what is left of each of the bears one, all with a line round them.
	CHECK(OfShapes + 4 <= Shapes(Play.Frame, StageView));

	Fight(Play, 300);
	Play.Scene->Objects()->Settings().Options.Port.CustomInterface = EStyle::OfMode;
	Play.Run(1);
	CHECK(From(PictureView, OfClassic) == 0);
	CHECK(From(StillView, OfClassic) == 0);
	CHECK(From(PictureView, OfRefined) != 0);
}

TEST_CASE("Whose gauges there are changes nothing of the fight", "[Games][Interface][Style][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FPlay Own = AtBears(Found, EReleaseId::PlayStation4Europe, EStyle::Refined);
	FPlay Other = AtBears(Found, EReleaseId::PlayStation4Europe, EStyle::Classic);
	std::size_t Rose = 0;
	for (int32 Times = 0; Times < 40; ++Times)
	{
		for (int32 Each = 0; Each < 30; ++Each)
		{
			Fight(Own, 1);
			Fight(Other, 1);
			Rose = std::max(Rose, DrawnFrom(Other.Frame, StillView, Other.Scene->Pictures(), OfClassic));
		}
		REQUIRE(Own.Player().HitPoints == Other.Player().HitPoints);
		const auto& Here = Own.Player().Objects->Objects();
		const auto& There = Other.Player().Objects->Objects();
		REQUIRE(Here.size() == There.size());
		for (std::size_t Body = 0; Body < Here.size(); ++Body)
		{
			REQUIRE(Here[Body]->HitPoints == There[Body]->HitPoints);
			REQUIRE(Here[Body]->Body.Motion.Position == There[Body]->Body.Motion.Position);
		}
	}
	// Blows were struck meanwhile, and told in Classic's figures.
	CHECK(Rose != 0);
}

TEST_CASE("Refined's icons tell what ails a player of Classic's", "[Games][ClassicGame][Style][GameData]")
{
	const auto Shown = [](int32 Poisoned)
	{
		FPortOptions Port;
		Port.Style = EStylePreset::Refined;
		FClassicPlayerKept Her = Strong();
		Her.Ailments[static_cast<std::size_t>(EClassicAilment::Poison)] = {static_cast<uint8>(Poisoned), 1.0f};
		FBook Book(Port);
		Book.Open("A1_3S.ZLD", 1, Her, 1, 3);
		REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
		constexpr int32 Opens = 40;
		for (int32 Each = 0; Each < Opens; ++Each) { Book.Step(); }
		REQUIRE((Book.Her()->Ailment(EClassicAilment::Poison) != 0) == (Poisoned != 0));
		return DrawnFrom(Book.Frame, ClassicViews::Cockpit, Book.Game->Pictures(), OfRefined);
	};
	CHECK(Shown(0) < Shown(2));
}

TEST_CASE("Refined's gauges tell of a Classic fight in the place of its own", "[Games][ClassicGame][Style][GameData]")
{
	const auto Fought = [](EStyle Interface)
	{
		FPortOptions Port;
		Port.Style = EStylePreset::Custom;
		Port.CustomInterface = Interface;
		FBook Book(Port);
		Book.Open("A1_3S.ZLD", 1, Strong(), 1, 3);
		REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
		REQUIRE(0 < Book.Until([&] { return Book.Plays().Round()->Left() == 3; }));
		struct FSeen
		{
			std::size_t Gauge, Hers, Feet, Risen = 0;
			int32 Life = 0;
		};
		const auto From = [&Book](std::size_t View, std::string_view File) { return DrawnFrom(Book.Frame, View, Book.Game->Pictures(), File); };
		FSeen Seen{From(ClassicViews::Cockpit, OfRefined), Book.Sprites(ClassicViews::Gauge), Shapes(Book.Frame, ClassicViews::Bodies)};
		// The bodies' view has nothing else of Refined's.
		const std::size_t AtFeet = From(ClassicViews::Bodies, OfRefined);
		CHECK((AtFeet != 0) == (Interface == EStyle::Refined));
		for (int32 Steps = 0; Steps < 12000 && !Book.IsWon(); ++Steps)
		{
			if (Book.ReadsTip()) { continue; }
			const FClassicCharacter* Nearest = nullptr;
			for (const auto& Each : Book.Game->Stage().World()->Actors())
			{
				const FClassicCharacter* const Foe = Each->AsCharacter();
				if (Foe == nullptr || !FBook::IsToBeat(*Foe)) { continue; }
				if (Nearest == nullptr || std::abs(Book.Way(Each->Place[0])) < std::abs(Book.Way(Nearest->Place[0]))) { Nearest = Foe; }
			}
			if (Nearest != nullptr) { (void)Book.GoesTo(Nearest->Place[0], 60.0f); }
			else { Book.Step(); }
			Book.Pad.Hold(EPadButton::Square, Steps % 40 == 0);
			Seen.Risen = std::max(Seen.Risen, From(ClassicViews::Bodies, OfRefined));
		}
		REQUIRE(Book.IsWon());
		// Numbers rose over them besides.
		CHECK((AtFeet < Seen.Risen) == (Interface == EStyle::Refined));
		Seen.Life = Book.Her()->Life();
		return Seen;
	};
	const auto Own = Fought(EStyle::OfMode);
	const auto Other = Fought(EStyle::Refined);
	CHECK(Own.Gauge == 0);
	CHECK(8 < Own.Hers);
	CHECK(8 < Other.Gauge);
	// The battle's clock is there in both, the parts and figures of her gauge are not.
	CHECK(Other.Hers + 12 < Own.Hers);
	CHECK(Other.Feet < Own.Feet);
	CHECK(Other.Life == Own.Life);
}
