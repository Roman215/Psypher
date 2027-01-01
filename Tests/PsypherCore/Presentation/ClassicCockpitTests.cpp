#include "Presentation/Classic/ClassicGauges.h"
#include "Presentation/Classic/ClassicLabels.h"
#include "Presentation/Classic/ClassicLessonPanel.h"
#include "Presentation/Classic/ClassicRadar.h"
#include "Presentation/Classic/ClassicResults.h"
#include "Presentation/Classic/ClassicRisings.h"
#include "Presentation/Classic/ClassicShow.h"
#include "Presentation/Classic/ClassicWindows.h"
#include "Presentation/RefinedViews.h"
#include "Simulation/Classic/ClassicChain.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicWaves.h"
#include "Simulation/Random/LibraryRandom.h"

#include "Support/ClassicEncounter.h"
#include "Support/ClassicPlay.h"
#include "Support/GameFiles.h"

#include <algorithm>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

namespace
{
	/** The interface's own art, as it is drawn into a list. */
	struct FInterface
	{
		Tests::FClassicArtOf Arts;
		std::vector<std::string> Messages;
		FClassicPen Pen;
		FLibraryRand Random{ELibraryRand::Wide};
		FDisplayList List;

		explicit FInterface(const FFoundRelease& Release)
			: Arts(Release), Pen(EReleaseId::PlayStation4Europe, {Arts.Find()({"INTERFACE.MBS", "INTERFACE.FTX"}).Animations, 1}, 0, Messages)
		{
		}
	};
}

TEST_CASE("The bosses' lives lie one after another on one bar, those of a boss's parts in places of their own", "[Presentation][ClassicCockpit][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FInterface Of(Release);
	struct FGauged final : Tests::FQuietFight
	{
		explicit FGauged(const FClassicPen& Pen) : Gauge(Pen) {}
		void ShowLifeOf(const FClassicFoe& Boss, std::optional<std::size_t> Place) override { Gauge.Add(Boss, Place); }
		FClassicBossGauge Gauge;
	};
	FGauged Fight(Of.Pen);
	const FClassicBossGauge& Gauge = Fight.Gauge;
	const auto Drawn = [&]
	{
		Fight.Gauge.Draw(Of.List);
		return Of.List.FinishFrame().Views()[ClassicViews::Cockpit].Items.size();
	};
	constexpr int32 Whole = FClassicBossGauge::Whole;
	const auto Begin = [&](std::array<uint16, 3> Kinds)
	{
		auto Made = std::make_unique<Tests::FEncounter>(Of.Arts.Find(), "", Kinds, 0, 300.0f, std::array<int32, 2>{20, 20});
		Made->World.Fight = &Fight;
		return Made;
	};
	const auto Sends = [](Tests::FEncounter& In, uint16 Kind, FClassicComing::ERank Rank)
	{
		SendClassicWave(In.World, In.Flags, std::array{FClassicComing{Kind, 1, FClassicFoe::EComes::FromAbove, 0, Rank}});
		return In.World.Actors().back()->AsCharacter()->AsFoe();
	};

	SECTION("Each sent as one")
	{
		const auto In = Begin({});
		CHECK(Drawn() == 0);
		Sends(*In, ClassicFoeKinds::Belial, FClassicComing::ERank::Common);
		CHECK(Drawn() == 0);
		auto* const First = const_cast<FClassicFoe*>(Sends(*In, ClassicFoeKinds::UnicornKnight, FClassicComing::ERank::MiddleBoss));
		REQUIRE(First->Kind() == ClassicFoeKinds::UnicornKnight);
		CHECK(Gauge.Length(0) == Whole);
		CHECK(Drawn() == 2);
		auto* const Second = const_cast<FClassicFoe*>(Sends(*In, ClassicFoeKinds::UnicornKnight, FClassicComing::ERank::Boss));
		CHECK(Gauge.Length(0) == Whole / 2);
		CHECK(Gauge.Length(1) == Whole);
		CHECK(Drawn() == 3);
		// Told once more, or healed past all it had, it changes nothing.
		Fight.Gauge.Add(*Second, std::nullopt);
		CHECK_FALSE(Gauge.Length(2).has_value());
		const int32 Most = First->MostLife();
		First->HaveLife(Most, Most / 2);
		CHECK(Gauge.Length(0) == Most / 2 * Whole / (Most * 2));
		CHECK(Gauge.Length(1) == (Most / 2 + Most) * Whole / (Most * 2));
		// Gone, it takes none of the bar with it.
		First->bGone = true;
		In->World.Step(false);
		In->World.Step(false);
		CHECK_FALSE(Gauge.Length(0).has_value());
		CHECK(Gauge.Length(1) == Whole / 2);
		CHECK(Drawn() == 2);
	}
	SECTION("Galon's heads as they are seen")
	{
		const auto In = Begin({ClassicFoeKinds::Galon, 0, 0});
		CHECK(Drawn() == 0);
		In->World.Step(false);
		for (std::size_t Place = 0; Place < 4; ++Place) { CHECK(Gauge.Length(Place).has_value()); }
		CHECK(Gauge.Length(3) == Whole);
		CHECK_FALSE(Gauge.Length(4).has_value());
	}
	SECTION("Darkover's life by a head of his")
	{
		const auto In = Begin({ClassicFoeKinds::Darkover, 0, 0});
		In->World.Step(false);
		CHECK(Gauge.Length(0) == Whole);
		CHECK_FALSE(Gauge.Length(1).has_value());
	}
}

TEST_CASE("In the dark the radar says where it would be that it shows nothing", "[Presentation][ClassicCockpit][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FInterface Of(Release);
	Tests::FEncounter Encounter(Of.Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
	FClassicRadar Radar(Of.Pen, 1, false);
	// Its art blinks, and moves a little.
	int32 Shown = 0;
	for (int32 Step = 0; Step < 60; ++Step)
	{
		Radar.Draw(Of.List, Encounter.World, 1.0f, true);
		const FDisplayFrame Frame = Of.List.FinishFrame();
		for (const FDisplayItem& Item : Frame.Views()[ClassicViews::Cockpit].Items)
		{
			const auto* const Sprite = std::get_if<FSpriteDrawItem>(&Item);
			REQUIRE(Sprite != nullptr);
			CHECK_THAT(Sprite->World.Rows[3][0], Catch::Matchers::WithinAbs(133.333, 0.01));
			CHECK_THAT(Sprite->World.Rows[3][1], Catch::Matchers::WithinAbs(-174.0, 2.0));
			++Shown;
		}
	}
	CHECK(Shown > 0);
}

TEST_CASE("A row of blows is told a blow at a time, or more of many, and stops at each ten", "[Presentation][ClassicCockpit]")
{
	FLibraryRand Random{ELibraryRand::Wide};
	FClassicChain Chain;
	CHECK(Chain.Step(Random) == FClassicChain::ETells::Nothing);
	CHECK_FALSE(Chain.Break());

	Chain.Add();
	CHECK(Chain.Step(Random) == FClassicChain::ETells::TooFew);
	CHECK_FALSE(Chain.Break());
	Chain.Add();
	// The next is told three steps after the one before it.
	CHECK(Chain.Step(Random) == FClassicChain::ETells::Nothing);
	CHECK(Chain.Step(Random) == FClassicChain::ETells::Nothing);
	CHECK(Chain.Step(Random) == FClassicChain::ETells::More);
	CHECK(Chain.Told() == 2);
	CHECK(Chain.Opacity() == 1.0f);

	for (int32 Blow = 0; Blow < 33; ++Blow) { Chain.Add(); }
	int32 Tens = 0, Last = Chain.Told(), Steps = 0;
	for (; Chain.Told() < Chain.Count(); ++Steps)
	{
		const FClassicChain::ETells Tells = Chain.Step(Random);
		CHECK((Tells == FClassicChain::ETells::Ten) == (Chain.Told() != Last && Chain.Told() % 10 == 0));
		CHECK(Chain.Told() / 10 - Last / 10 <= 1);
		CHECK((Last % 10 == 0 || Chain.Told() <= (Last / 10 + 1) * 10));
		if (Tells == FClassicChain::ETells::Ten) { ++Tens; }
		Last = Chain.Told();
	}
	CHECK(Tens == 3);
	CHECK(Chain.Told() == 35);
	// Of many to tell there are several at once.
	CHECK(Steps < 33 * 3);

	// It fades at last, and the next blow begins anew.
	for (int32 Step = 0; Step < 240 + 35 - 60; ++Step) { Chain.Step(Random); }
	CHECK(Chain.Opacity() == 0.5f);
	for (int32 Step = 0; Step < 60; ++Step) { Chain.Step(Random); }
	CHECK(Chain.Opacity() == 0.0f);
	Chain.Add();
	CHECK(Chain.Count() == 1);
	Chain.Add();
	CHECK(Chain.Break());
	CHECK(Chain.Count() == 0);
	CHECK(Chain.Opacity() == 1.0f);
}

TEST_CASE("Classic's figures have a picture for each letter they are told, in every release", "[Presentation][ClassicCockpit][GameData]")
{
	const auto Which = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe, EReleaseId::PlayStation4America, EReleaseId::PlayStation4Japan);
	PSYPHER_REQUIRE_RELEASE(Release, Which);
	FInterface Of(Release);
	FClassicFigures Figures(Of.Pen, ClassicViews::Cockpit, {0.0f, 0.0f}, 1.0f);
	std::string Letters = "/:=*-!";
	for (char Each = '0'; Each <= '9'; ++Each) { Letters += Each; }
	for (char Each = 'A'; Each <= 'Z'; ++Each) { Letters += {Each, static_cast<char>(Each - 'A' + 'a')}; }
	for (const char Each : Letters)
	{
		CAPTURE(Each);
		Figures.Set(std::string(1, Each));
		Figures.Draw(Of.List);
		CHECK_FALSE(Of.List.FinishFrame().Views()[ClassicViews::Cockpit].Items.empty());
	}
}

TEST_CASE("Classic's figures come one after another, stand, and go", "[Presentation][ClassicCockpit][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FInterface Of(Release);
	const auto StepsUntilGone = [&Of](FClassicFigures& Figures)
	{
		int32 Steps = 0;
		for (; Steps < 200 && !Figures.IsGone(); ++Steps)
		{
			Figures.Step(Of.Random);
			Figures.Draw(Of.List);
			(void)Of.List.FinishFrame();
		}
		return Steps;
	};
	const auto Drawn = [&Of](FClassicFigures& Figures)
	{
		Figures.Draw(Of.List);
		return Of.List.FinishFrame().Views()[ClassicViews::Cockpit].Items.size();
	};
	FClassicFigures Figures(Of.Pen, ClassicViews::Cockpit, {0.0f, 0.0f}, 1.0f);
	CHECK(Figures.IsGone());
	Figures.Set("12");
	const std::size_t Two = Drawn(Figures);
	CHECK(0 < Two);
	// One of them comes three steps behind the other.
	Figures.Clear();
	Figures.Say("12");
	std::array<int32, 3> StepsWith{};
	for (int32 Step = 0; Step < 10; ++Step)
	{
		Figures.Step(Of.Random);
		++StepsWith[Drawn(Figures) * 2 / Two];
	}
	CHECK(0 < StepsWith[1]);
	CHECK(0 < StepsWith[2]);

	Figures.Rest();
	Figures.Go(FClassicFigures::EGoes::Away);
	const int32 One = StepsUntilGone(Figures);
	CHECK(0 < One);
	CHECK(One < 60);
	// What it says next is new, and the last goes later than the first.
	Figures.Say("12345");
	Figures.Go(FClassicFigures::EGoes::Up);
	Figures.Step(Of.Random);
	CHECK_FALSE(Figures.IsGone());
	CHECK(12 < StepsUntilGone(Figures));
	CHECK(Figures.Text().empty());

	CHECK(ClassicNumberText("%06d", 303) == "000303");
	CHECK(ClassicClockText(3600 + 90) == "01:01:50");
}

TEST_CASE("The numbers over a body rise one behind the other", "[Presentation][ClassicCockpit][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FInterface Of(Release);
	Tests::FEncounter Encounter(Of.Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
	FClassicWorld& World = Encounter.World;
	FClassicPlayer& Her = *Encounter.Her;
	FClassicRisings Risings(Of.Pen);
	Risings.Tell(Her, 49, false);
	Risings.Tell(Her, 72, false);
	Risings.Tell(Her, ClassicNumberText(FClassicLabels::Of(ELanguage::English).Ails[0], 1));
	const auto Step = [&]
	{
		Risings.Step(World, 1.0f, Of.Random);
		Risings.Draw(Of.List);
		(void)Of.List.FinishFrame();
	};
	Step();
	REQUIRE(Risings.All().size() == 3);
	CHECK(Risings.All()[0].Clock.has_value());
	CHECK(Risings.All()[0].Figures.Text() == "49");
	CHECK_FALSE(Risings.All()[1].Clock.has_value());
	const float From = Risings.All()[0].Figures.Place()[1];
	for (int32 Each = 0; Each < 10; ++Each) { Step(); }
	CHECK(Risings.All()[0].Figures.Place()[1] == From - 30.0f);
	CHECK_FALSE(Risings.All()[1].Clock.has_value());
	for (int32 Each = 0; Each < 5; ++Each) { Step(); }
	const auto Second = std::ranges::find(Risings.All(), "72", &FClassicRisings::FRising::Text);
	REQUIRE(Second != Risings.All().end());
	CHECK(Second->Clock.has_value());
	// The words stand for two seconds.
	int32 Steps = 0;
	for (; Steps < 300 && !Risings.All().empty(); ++Steps) { Step(); }
	CHECK(120 < Steps);
	CHECK(Steps < 150);

	// Nothing rises over one who is gone.
	Risings.Tell(Her, 5, true);
	Step();
	CHECK(Risings.All().size() == 1);
	World.Clear();
	Step();
	CHECK(Risings.All().empty());
}

TEST_CASE("That an ailment is kept off rises over a body but while the same words rose over it last", "[Presentation][ClassicCockpit][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FInterface Of(Release);
	Tests::FEncounter Encounter(Of.Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
	FClassicPlayer& Her = *Encounter.Her;
	FClassicRisings Risings(Of.Pen);
	const FClassicLabels& Labels = FClassicLabels::Of(ELanguage::English);
	constexpr int32 Poison = 1, Frog = 4, Paralysis = 0;
	Risings.Resisted(Her, Labels.Resists[0], Poison);
	Risings.Resisted(Her, Labels.Resists[0], Poison);
	CHECK(Risings.All().size() == 1);
	Risings.Resisted(Her, Labels.Resists[3], Frog);
	Risings.Resisted(Her, Labels.Resists[0], Poison);
	CHECK(Risings.All().size() == 3);
	// Paralysis's words are numbered as a number is: they do not rise over one.
	Risings.Tell(Her, 12, false);
	Risings.Resisted(Her, Labels.Resists[4], Paralysis);
	CHECK(Risings.All().size() == 4);
	CHECK(Risings.All().back().Text == "12");
	// Once those before are gone, the same words rise again.
	for (int32 Each = 0; Each < 600 && !Risings.All().empty(); ++Each)
	{
		Risings.Step(Encounter.World, 1.0f, Of.Random);
		Risings.Draw(Of.List);
		(void)Of.List.FinishFrame();
	}
	REQUIRE(Risings.All().empty());
	Risings.Resisted(Her, Labels.Resists[4], Paralysis);
	CHECK(Risings.All().size() == 1);
	CHECK(std::string(Labels.Resists[4]) == "Resist");
	CHECK(std::string(FClassicLabels::Of(ELanguage::French).Resists[2]) == "R\xE9sistance feu");
}

TEST_CASE("How a Classic battle went is counted up, the faster with the button held", "[Presentation][ClassicCockpit][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	const auto Tell = [&Release](bool bHeld)
	{
		FInterface Of(Release);
		std::vector<int32> Heard;
		FClassicScore Score;
		Score.ForTime = 400;
		Score.ForWounds = 300;
		Score.FromBefore = 50;
		Score.Whole = 750;
		Score.Rank = 1;
		FClassicResults Results(Of.Pen, FClassicLabels::Of(ELanguage::German), {3000, 42, Score}, [&Heard](int32 Number) { Heard.push_back(Number); });
		FClassicPad Pad;
		FPadState Held;
		Held.Hold(EPadButton::Square, bHeld);
		int32 Steps = 0, Whole = 0;
		bool bRank = false;
		for (; Steps < 4000 && !Results.IsOver(); ++Steps)
		{
			Pad.Advance(Held, true);
			Results.Step(Pad, Of.Random);
			Results.Draw(Of.List);
			(void)Of.List.FinishFrame();
			// How good it was is told last.
			if (!bRank && Results.ShowsRank()) { CHECK(Results.Whole() == Score.Whole); }
			bRank = Results.ShowsRank();
			Whole = Results.Whole();
		}
		CHECK(Results.IsOver());
		CHECK(Whole == Score.Whole);
		CHECK(bRank);
		CHECK(Heard.front() == 0x15D);
		CHECK(std::ranges::count(Heard, 0x155) == 1);
		CHECK(std::ranges::count(Heard, 0x157) == 4);
		CHECK(100 < std::ranges::count(Heard, 0x156) + (bHeld ? 60 : 0));
		return Steps;
	};
	const int32 Slow = Tell(false), Fast = Tell(true);
	CHECK(Slow < 1500);
	CHECK(Fast * 2 < Slow);
}

TEST_CASE("The cloth a Classic battle's results are told on hangs from the edge of the picture, however wide", "[Presentation][ClassicCockpit][Wide][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	constexpr float Usual = FScreenSpan::Usual;
	for (const float Width : {Usual, 2520.0f, 2.0f * Usual})
	{
		CAPTURE(Width);
		FInterface Of(Release);
		SetupRefinedViews(Of.List, Width);
		SetupClassicViews(Of.List);
		Of.List.Screen.Shown = Width;
		FClassicResults Results(Of.Pen, FClassicLabels::Of(ELanguage::English), {3000, 42, FClassicScore()}, [](int32) {});
		const FClassicPad Pad;
		std::vector<float> Lefts;
		int32 Black = 0;
		for (int32 Steps = 0; Steps < 4000; ++Steps)
		{
			Results.Step(Pad, Of.Random);
			if (Results.IsOver()) { break; }
			Results.Draw(Of.List);
			const FDisplayFrame Frame = Of.List.FinishFrame();
			const FDisplayView& Shown = Frame.Views()[ClassicViews::Lines];
			const auto Across = [&](const FMatrix44& World, float X) { return TransformPoint(Shown.Settings.Pixels, TransformPoint(World, X, 0.0f)[0], 0.0f)[0]; };
			// Past the original's edge it is one black piece, under the art, whose own ends a little beyond that.
			if (const auto* const Shape = std::get_if<FShapeDrawItem>(&Shown.Items.front()))
			{
				++Black;
				CHECK(Width <= Across(Shape->World, Shape->Vertices[1].Position[0]));
				CHECK(Shape->Vertices[0].Colour == std::array<uint8, 4>{0, 0, 0, 255});
				if (25 < Steps && Steps < 100) { CHECK(Across(Shape->World, Shape->Vertices[0].Position[0]) < (Width + Usual) * 0.5f); }
			}
			// The cloth is drawn first; not all its pieces have come as it begins.
			float Left = Width * 2.0f;
			std::optional<uint32> Cloth;
			for (const FDisplayItem& Item : Shown.Items)
			{
				const auto* const Sprite = std::get_if<FSpriteDrawItem>(&Item);
				if (Sprite == nullptr || Sprite->Source.Sprite != Cloth.value_or(Sprite->Source.Sprite)) { continue; }
				Cloth = Sprite->Source.Sprite;
				if (Sprite->Extent[0] < Sprite->Extent[2]) { Left = std::min(Left, Across(Sprite->World, Sprite->Extent[0])); }
			}
			Lefts.push_back(Left);
		}
		CHECK(Results.IsOver());
		CHECK((Black == 0) == (Width == Usual));
		// It comes in from beyond the picture, and hangs where the original's does.
		CHECK(Width - 40.0f < Lefts.front());
		CHECK(Lefts[24] == Catch::Approx((Width + Usual) * 0.5f - 898.0f).margin(5.0));
	}
}

TEST_CASE("The marks of Classic's lessons stand about what they speak of in her gauge", "[Presentation][ClassicLessons][Wide][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FInterface Of(Release);
	// Her POW, the levels of her life and of her strength, her stone: their places as they are drawn.
	constexpr std::array<std::array<float, 2>, 4> Gauge{{{-262.0f, -194.0f}, {-317.0f, -179.0f}, {-358.0f, -179.0f}, {-358.0f, -139.0f}}};
	constexpr std::array<float, 2> Off{-122.0f, 7.0f};
	for (int32 Kind = 1; Kind <= static_cast<int32>(Gauge.size()); ++Kind)
	{
		CAPTURE(Kind);
		FClassicLessonPanel Mark(Of.Pen, Kind);
		for (const std::array<float, 2>& By : {std::array<float, 2>{}, Off})
		{
			Mark.Step();
			Mark.Draw(Of.List, true, By);
			const FDisplayFrame Frame = Of.List.FinishFrame();
			int32 Drawn = 0;
			for (const FDisplayView& View : Frame.Views())
			{
				for (const FDisplayItem& Item : View.Items)
				{
					const FSpriteDrawItem& Sprite = std::get<FSpriteDrawItem>(Item);
					const std::array<float, 2> Middle = TransformPoint(Sprite.World, (Sprite.Extent[0] + Sprite.Extent[2]) * 0.5f, (Sprite.Extent[1] + Sprite.Extent[3]) * 0.5f);
					for (std::size_t Axis = 0; Axis < 2; ++Axis) { CHECK(Middle[Axis] - By[Axis] == Catch::Approx(Gauge[static_cast<std::size_t>(Kind - 1)][Axis]).margin(6.0)); }
					++Drawn;
				}
			}
			CHECK(0 < Drawn);
		}
		// With her gauge away there is nothing to stand about.
		Mark.Draw(Of.List, false);
		const FDisplayFrame Without = Of.List.FinishFrame();
		for (const FDisplayView& View : Without.Views()) { CHECK(View.Items.empty()); }
	}
}

TEST_CASE("Classic's words at the foot give way to a lesson's, and a lesson's to what is open over them", "[Presentation][ClassicLessons][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FInterface Of(Release);
	Of.Messages.assign(0x2000, "A");
	const FClassicPen Pen(EReleaseId::PlayStation4Europe, {Of.Arts.Find()({"INTERFACE.MBS", "INTERFACE.FTX"}).Animations, 1}, 0, Of.Messages);
	FClassicWindows Windows(Pen, [](int32) {});
	const FClassicPad Pad;
	constexpr int32 HintSays = 0x100, LessonSays = 0x101;
	const auto Items = [&](const FClassicCovered& Covered)
	{
		Windows.Draw(Of.List, Covered);
		const FDisplayFrame Frame = Of.List.FinishFrame();
		std::size_t Count = 0;
		for (const FDisplayView& View : Frame.Views()) { Count += View.Items.size(); }
		return Count;
	};
	const auto Runs = [&](int32 Steps)
	{
		for (int32 Each = 0; Each < Steps; ++Each)
		{
			Windows.Hint(HintSays);
			Windows.Step(Pad, nullptr, 1.0f);
			(void)Items({});
		}
	};
	Runs(40);
	REQUIRE(Windows.FootLine() != nullptr);
	CHECK(0 < Items({}));
	// Both stand in one place: the lesson's is seen, unless it is covered, and then neither is.
	Windows.Teach(LessonSays, true);
	Runs(40);
	REQUIRE(Windows.LessonLine() != nullptr);
	CHECK(0 < Items({}));
	CHECK(Items({.bLesson = true}) == 0);
	CHECK(Items({.bAll = true}) == 0);
	// While the lessons are given, none is asked for.
	Windows.EndTeaching();
	Windows.BarHints(true);
	Runs(120);
	CHECK(Windows.FootLine() == nullptr);
	CHECK(Items({}) == 0);
	Windows.BarHints(false);
	Runs(40);
	CHECK(Windows.FootLine() != nullptr);
}
