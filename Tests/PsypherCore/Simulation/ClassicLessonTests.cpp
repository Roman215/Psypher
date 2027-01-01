#include "Presentation/Classic/ClassicLessonPanel.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicMixing.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Support/ClassicFixture.h"
#include "Support/ClassicPlay.h"
#include "Support/Environment.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

namespace
{
	/** Gwendolyn alone on the flat ground, given lessons. */
	struct FTaught
	{
		const FSpriteAnimationSet Set = Tests::Animations(0x100, 3);
		FClassicWorld World;
		FClassicPad Pad;
		FClassicFlags Flags;
		FClassicLessons Lessons;
		FClassicPlayer* Her = nullptr;

		FTaught()
		{
			Tests::PlayOnFlatGround(World, [this](const FClassicArtFiles&) { return FClassicArt{&Set, 1}; });
			Her = &Tests::AddPlayer(World, Pad, Flags);
			World.Played = Her;
			World.Lessons = &Lessons;
			Her->Place = {5000.0f, 1000.0f};
		}

		void Play(const char* Text)
		{
			for (const FPadState& Held : Tests::Script(Text))
			{
				Pad.TakeButtons(Flags);
				Pad.Advance(Held, true);
				World.Step(false);
				World.Settle(false);
				World.Show(false);
			}
		}
	};

	FClassicCarried PhialOf(int32 Number)
	{
		FClassicCarried Phial = *FClassicCarried::Of(ClassicItem::Phial);
		Phial.Number = static_cast<uint8>(Number + 26);
		return Phial;
	}
}

TEST_CASE("Classic's lessons wait for what she does, and count what they hold back", "[Simulation][ClassicLessons]")
{
	FClassicLessons Lessons;
	// Only the lesson waited for passes, and only while it is.
	Lessons.Pass(ClassicLesson::FirstLeap);
	Lessons.Wait(ClassicLesson::FirstLeap);
	CHECK_FALSE(Lessons.IsDone());
	Lessons.Pass(ClassicLesson::Strikes);
	CHECK(Lessons.Waits(ClassicLesson::FirstLeap));
	Lessons.Pass(ClassicLesson::FirstLeap);
	CHECK(Lessons.IsDone());
	CHECK_FALSE(Lessons.Waits(ClassicLesson::FirstLeap));

	// Each hold is let go by one of its own, and none goes below nothing.
	Lessons.HoldBack(ClassicHeld::Leap);
	Lessons.HoldBack(ClassicHeld::Leap);
	Lessons.LetGo(ClassicHeld::Leap);
	CHECK(Lessons.IsHeldBack(ClassicHeld::Leap));
	Lessons.LetGo(ClassicHeld::Leap);
	Lessons.LetGo(ClassicHeld::Leap);
	CHECK_FALSE(Lessons.IsHeldBack(ClassicHeld::Leap));
	Lessons.HoldBack(ClassicHeld::Leap);
	CHECK(Lessons.IsHeldBack(ClassicHeld::Leap));
	CHECK_FALSE(Lessons.BarsPause());
	Lessons.BarPiece(ClassicPiece::Pause);
	CHECK(Lessons.BarsPause());

	// Of the things, and of the phials, all are barred but the last one freed.
	const FClassicCarried Seed = *FClassicCarried::Of(5), Food = *FClassicCarried::Of(6);
	CHECK_FALSE(Lessons.IsBarred(Seed));
	Lessons.FreeOnly(5);
	CHECK(Lessons.BarsThings());
	CHECK_FALSE(Lessons.IsBarred(Seed));
	CHECK(Lessons.IsBarred(Food));
	Lessons.FreeAll();
	CHECK_FALSE(Lessons.IsBarred(Food));
	Lessons.FreeOnlyPhials(9);
	CHECK_FALSE(Lessons.IsBarred(PhialOf(9)));
	CHECK(Lessons.IsBarred(PhialOf(10)));
}

TEST_CASE("Classic's lesson of taking passes by what was let fall for it, or by anything while nothing was", "[Simulation][ClassicLessons]")
{
	FTaught Taught;
	const FClassicCarried Food = *FClassicCarried::Of(6);
	const FClassicItem& Other = FClassicItem::Given(Taught.World, Taught.Flags, Food, {4000.0f, 1000.0f});
	const FClassicItem& Let = FClassicItem::Given(Taught.World, Taught.Flags, Food, {6000.0f, 1000.0f});
	Taught.Lessons.Wait(ClassicLesson::TakesUp);
	Taught.Lessons.Dropped = &Let;
	Taught.Lessons.Took(Other);
	CHECK_FALSE(Taught.Lessons.IsDone());
	Taught.Lessons.Took(Let);
	CHECK(Taught.Lessons.IsDone());
	CHECK(Taught.Lessons.Dropped == nullptr);
	Taught.Lessons.Wait(ClassicLesson::TakesThing);
	Taught.Lessons.Took(Other);
	CHECK(Taught.Lessons.IsDone());
}

TEST_CASE("Classic's phials barred by a lesson do not mix, nor two of one number", "[Simulation][ClassicLessons]")
{
	FClassicFlags Flags;
	FClassicLessons Lessons;
	CHECK(MixClassic(PhialOf(9), PhialOf(9), Flags, &Lessons));
	Lessons.FreeOnlyPhials(9);
	CHECK_FALSE(MixClassic(PhialOf(9), PhialOf(9), Flags, &Lessons));
	CHECK_FALSE(MixClassic(PhialOf(9), PhialOf(10), Flags, &Lessons));
	Lessons.FreeOnlyPhials(10);
	const std::optional<FClassicMixed> Mixed = MixClassic(PhialOf(9), PhialOf(10), Flags, &Lessons);
	REQUIRE(Mixed);
	CHECK(Mixed->Number == 90);
}

TEST_CASE("Classic's pad refuses a button, and is withheld whole", "[Simulation][ClassicLessons]")
{
	FClassicPad Pad;
	FPadState Square;
	Square.Buttons.set(static_cast<std::size_t>(EPadButton::Square));
	Pad.Advance(Square, true);
	CHECK(Pad.Pressed(EClassicButton::Strike));
	Pad.Refuse(EClassicButton::Strike, true);
	CHECK_FALSE(Pad.Pressed(EClassicButton::Strike));
	CHECK(Pad.Haste(EClassicButton::Strike) == 0);
	Pad.Refuse(EClassicButton::Strike, false);
	CHECK(Pad.Pressed(EClassicButton::Strike));
	Pad.Withhold(true);
	CHECK_FALSE(Pad.Pressed(EClassicButton::Strike));
	CHECK_FALSE(Pad.AnyPressed());
	Pad.Withhold(false);
	CHECK(Pad.AnyPressed());
}

TEST_CASE("Classic's Gwendolyn passes the lessons of the leap and the strike by doing them", "[Simulation][ClassicLessons]")
{
	FTaught Taught;
	Taught.Lessons.Wait(ClassicLesson::FirstLeap);
	Taught.Play("1:X 60");
	CHECK(Taught.Lessons.IsDone());

	// Barred from striking, she does not.
	Taught.Lessons.Wait(ClassicLesson::Strikes);
	Taught.Pad.Refuse(EClassicButton::Strike, true);
	Taught.Pad.Refuse(EClassicButton::StrikeHeld, true);
	Taught.Play("1:S 30");
	CHECK_FALSE(Taught.Lessons.IsDone());
	Taught.Pad.Refuse(EClassicButton::Strike, false);
	Taught.Pad.Refuse(EClassicButton::StrikeHeld, false);
	Taught.Play("1:S 60");
	CHECK(Taught.Lessons.IsDone());
}

TEST_CASE("While Classic's lessons are given, nothing ails her more and no blow fells her", "[Simulation][ClassicLessons]")
{
	FTaught Taught;
	Taught.Lessons.bOn = true;
	Taught.Her->SetAilment(EClassicAilment::Poison, 1);
	CHECK(Taught.Her->Ailment(EClassicAilment::Poison) == 0);
	Taught.Lessons.bOn = false;
	Taught.Her->SetAilment(EClassicAilment::Poison, 1);
	CHECK(Taught.Her->Ailment(EClassicAilment::Poison) == 1);
	// What ails her may still lessen.
	Taught.Lessons.bOn = true;
	Taught.Her->SetAilment(EClassicAilment::Poison, 0);
	CHECK(Taught.Her->Ailment(EClassicAilment::Poison) == 0);
}

TEST_CASE("A Classic lesson's dark comes by four a step to its most, and goes the same way", "[Presentation][ClassicLessons]")
{
	const FSpriteAnimationSet Set;
	const std::vector<std::string> Messages;
	const FClassicPen Pen{EReleaseId::PlayStation4Europe, {&Set, 1}, 0, Messages};
	FClassicLessonPanel Dark(Pen, FClassicLessonPanel::Dark);
	CHECK(Dark.Shade() == 0);
	Dark.Step();
	CHECK(Dark.Shade() == 4);
	for (int32 Step = 1; Step < 25; ++Step) { Dark.Step(); }
	CHECK(Dark.Shade() == FClassicLessonPanel::MostShade);
	Dark.Close();
	int32 Steps = 0;
	for (; !Dark.IsGone() && Steps < 100; ++Steps) { Dark.Step(); }
	CHECK(Steps == 21);
	CHECK(Dark.Shade() == 0);

	// A mark is gone as soon as it is closed.
	FClassicLessonPanel Mark(Pen, 1);
	Mark.Step();
	CHECK_FALSE(Mark.IsGone());
	Mark.Close();
	Mark.Step();
	CHECK(Mark.IsGone());
}
