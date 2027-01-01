#include "Foundation/Sha1.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Support/ClassicFixture.h"
#include "Support/ClassicPlay.h"
#include "Support/ClassicPlayerCases.h"
#include "Support/ClassicQuietFight.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	/** One of the players (Gwendolyn, when none is named) alone on the flat ground, as the oracle has her. */
	struct FAlone
	{
		FClassicWorld World;
		FClassicPad Pad;
		FClassicFlags Flags;
		FClassicPlayer* Her = nullptr;

		/** Nobody fights there, and the pad is read for it. */
		struct FHome final : Tests::FQuietFight
		{
			bool IsAtHome() const override { return true; }
		};
		FHome Home;

		explicit FAlone(std::function<FClassicArt(const FClassicArtFiles&)> FindArt, Tests::FMakesPlayer Make = MakeClassicGwendolyn)
		{
			Tests::PlayOnFlatGround(World, std::move(FindArt));
			Her = &Tests::AddPlayer(World, Pad, Flags, Make);
			World.Played = Her;
			Her->Place = {5000.0f, 1000.0f};
		}

		/** Hurt by so much, of a most that meals have added to, she comes to rest by her stone at that step (none: she does not). */
		int32 Hurt = 0;
		static constexpr int32 RestsAt = 30, Fed = 350;
		int32 Steps = 0;

		/** The options' words she is played with, or that she is at home, or how much she has to rest for. */
		void Take(const std::string& Words)
		{
			constexpr std::string_view Rests = "rests=";
			const bool bAtHome = Words == "home", bRests = Words.starts_with(Rests);
			Tests::SetWords(Flags, bAtHome || bRests ? std::string() : Words);
			if (bRests)
			{
				Hurt = std::stoi(Words.substr(Rests.size()));
				FClassicPlayerKept Kept = Her->Keep();
				Kept.Life = Her->MostLife() + Fed - Hurt;
				Kept.Fed = Fed;
				Her->PutBack(Kept);
			}
			Pad.BeAtHome(bAtHome);
			if (bAtHome) { World.Fight = &Home; }
		}

		void Step(const FPadState& Held)
		{
			if (Steps++ == RestsAt && Hurt != 0) { Her->SetState(ClassicDoes::Rests); }
			Pad.TakeButtons(Flags);
			Pad.Advance(Held, true);
			World.Step(false);
			World.Settle(false);
			World.Show(false);
		}

		std::string Tell() const { return Tests::TellPlayer(*Her) + (Hurt != 0 ? " life=" + std::to_string(Her->Life()) : std::string()); }
	};
}

TEST_CASE("A finger's stick has one way at a time in the Classic game's menus, and both in play", "[Simulation][ClassicPlayer]")
{
	using enum EClassicButton;
	FClassicPad Pad;
	FPadState Slanted;
	Slanted.Push(EPadAxis::LeftX, 0.8f);
	Slanted.Push(EPadAxis::LeftY, 0.7f);
	const auto Read = [&](EClassicButton Way) { return Pad.Pressed(Way) && Pad.Repeats(Way, 20, 5); };
	Pad.Advance(Slanted, true);
	CHECK((Read(Right) && Read(Down)));
	Pad.Advance({}, true);
	Slanted.bByFinger = true;
	Slanted.Points = EPadButton::Right;
	Pad.Advance(Slanted, true);
	CHECK((Read(Right) && !Read(Down)));
	CHECK((Pad.Held(Right) && Pad.Held(Down)));
	Pad.IgnoreHeld();
	CHECK_FALSE(Read(Right));
	// Pushed too little to point a way, it goes none in them.
	Pad.Advance({}, true);
	Slanted.Points.reset();
	Pad.Advance(Slanted, true);
	CHECK((!Read(Right) && !Read(Down) && Pad.Held(Right)));
}

TEST_CASE("The Classic game's pad counts quick presses and is asked by the buttons the options give", "[Simulation][ClassicPlayer]")
{
	FClassicPad Pad;
	FPadState Square, None;
	Square.Buttons.set(static_cast<std::size_t>(EPadButton::Square));
	Pad.Advance(Square, true);
	CHECK(Pad.Haste(EClassicButton::Strike) == 13);
	// Held it keeps what it counts for; up it loses one a step, and either way all of it after twenty.
	for (int32 Step = 2; Step < 20; ++Step) { Pad.Advance(Square, true); }
	CHECK(Pad.Haste(EClassicButton::Strike) == 13);
	Pad.Advance(Square, true);
	CHECK(Pad.Haste(EClassicButton::Strike) == 0);
	for (const FPadState* Each : {&None, &Square, &None, &None, &Square}) { Pad.Advance(*Each, true); }
	CHECK(Pad.Haste(EClassicButton::Strike) == 24);
	CHECK(Pad.Released(EClassicButton::Jump, 25));
	CHECK_FALSE(Pad.Released(EClassicButton::Strike, 1));

	CHECK(Pad.Held(EClassicButton::StrikeHeld));
	FClassicFlags Flags;
	Flags.SetWord(ClassicWord::FirstButton + 2, 4);
	Flags.SetWord(ClassicWord::FirstButton + 1, 2);
	Pad.TakeButtons(Flags);
	CHECK_FALSE(Pad.Held(EClassicButton::StrikeHeld));
	CHECK(Pad.Pressed(EClassicButton::Jump));
	// Not read until it is let go, whatever else its button does.
	Pad.Ignore(EClassicButton::Jump);
	CHECK_FALSE(Pad.Pressed(EClassicButton::Jump));
	CHECK(Pad.Pressed(EClassicButton::Strike));
	Pad.Advance(None, true);
	Pad.Advance(Square, true);
	CHECK(Pad.Pressed(EClassicButton::Jump));
	// At home neither the strike nor the leap is read, but what else the button does is.
	Pad.BeAtHome(true);
	CHECK_FALSE(Pad.Pressed(EClassicButton::Jump));
	CHECK_FALSE(Pad.Held(EClassicButton::Strike));
	CHECK(Pad.Held(EClassicButton::Square));
	Pad.BeAtHome(false);
	CHECK(Pad.Pressed(EClassicButton::Jump));

	// A phone's way back leaves the menus and pauses, once until it is let go.
	FPadState Back;
	Back.bGoesBack = true;
	Pad.Advance(None, true);
	Pad.Advance(Back, true);
	CHECK(Pad.Pressed(EClassicButton::Cancel));
	CHECK(Pad.Pressed(EClassicButton::Pause));
	CHECK_FALSE(Pad.Held(EClassicButton::Strike));
	CHECK_FALSE(Pad.Rests());
	Pad.IgnoreHeld();
	CHECK_FALSE(Pad.Pressed(EClassicButton::Cancel));
	Pad.Advance(None, true);
	Pad.Advance(Back, true);
	CHECK(Pad.Pressed(EClassicButton::Cancel));
	Pad.Advance(Back, true);
	CHECK_FALSE(Pad.Pressed(EClassicButton::Cancel));
	CHECK(Pad.Held(EClassicButton::Cancel, 2));
}

TEST_CASE("Classic's Gwendolyn strikes until she is spent, and buttons pressed bring her to herself", "[Simulation][ClassicPlayer]")
{
	const FSpriteAnimationSet Set = Tests::Animations(0x100, 3);
	FAlone Alone([&Set](const FClassicArtFiles&) { return FClassicArt{&Set, 1}; });
	for (const FPadState& Pad : Tests::Script("2")) { Alone.Step(Pad); }
	CHECK(Alone.Her->State() == ClassicDoes::Stands);
	CHECK(Alone.Her->Place == FClassicActor::FPoint{5000.0f, 1000.0f});
	const std::vector<FPadState> Pads = Tests::Script("4:S 4");
	float Least = FClassicPlayer::MostPow;
	for (std::size_t Step = 0; !Alone.Her->IsSpent() && Step < 4000; ++Step)
	{
		Alone.Step(Pads[Step % Pads.size()]);
		CHECK(Alone.Her->Pow() <= Least);
		Least = Alone.Her->Pow();
	}
	REQUIRE(Alone.Her->IsSpent());
	CHECK(Least == 0.0f);
	const auto Recovers = [&Alone](const char* Text)
	{
		const float Before = Alone.Her->Pow();
		for (const FPadState& Pad : Tests::Script(Text)) { Alone.Step(Pad); }
		return Alone.Her->Pow() - Before;
	};
	Recovers("200");
	CHECK(Alone.Her->State() == ClassicDoes::ComesTo);
	const float Alone30 = Recovers("30");
	const float Pressed30 = Recovers("2:O 2 2:O 2 2:O 2 2:O 2 2:O 2 2:O 2 6");
	CHECK(Alone30 == Catch::Approx(10.0f));
	CHECK(Pressed30 == Catch::Approx(15.0f));
	Recovers("300");
	CHECK_FALSE(Alone.Her->IsSpent());
	CHECK(Alone.Her->State() == ClassicDoes::Stands);
	CHECK(Alone.Her->Pow() == FClassicPlayer::MostPow);
}

TEST_CASE("Classic's Gwendolyn comes into an area onto its ground, but into the one whose ground holds nothing as she is", "[Simulation][ClassicPlayer]")
{
	const FSpriteAnimationSet Set = Tests::Animations(0x100, 3);
	for (const int32 Area : {ClassicArea::Volcano, ClassicArea::Groundless})
	{
		FAlone Alone([&Set](const FClassicArtFiles&) { return FClassicArt{&Set, 1}; });
		Alone.World.Area = Area;
		Alone.Her->Place = {5000.0f, 500.0f};
		Alone.Step({});
		CHECK(Alone.Her->State() != ClassicDoes::ComesIn);
		CHECK((Alone.Her->Place[1] == 1000.0f) == (Area != ClassicArea::Groundless));
	}
}

TEST_CASE("The heart of Classic's players beats in the steps the original begins it in, while they are spent", "[Simulation][ClassicPlayer][Vibration][GameData]")
{
	struct FHeard final : Tests::FQuietFight
	{
		void HeartBeats() override { Beats.push_back(Step); }

		int32 Step = 0;
		std::vector<int32> Beats;
	};
	struct FBeating
	{
		std::string_view Who;
		std::string Script;
		/** By the original. */
		std::vector<int32> Beats;
	};
	const auto CaseOf = [](std::string_view Who, std::string_view Name)
	{
		const auto Case = std::ranges::find_if(Tests::ClassicPlayerCases, [&](const Tests::FClassicPlayerCase& It) { return It.Who == Who && It.Name == Name; });
		REQUIRE(Case != Tests::ClassicPlayerCases.end());
		return std::string(Case->Script);
	};
	std::string Tires = "20 ";
	for (int32 Blow = 0; Blow < 260; ++Blow) { Tires += "4:S 4 "; }
	const std::array Told{
		FBeating{"gwendolyn", Tires + "300 60:R 20 30:L 3:X 200", {953, 1003, 1053, 1103, 2073, 2123, 2173, 2223, 2273}},
		FBeating{"oswald", CaseOf("oswald", "his rage ends as he strikes"), {429, 479}},
		// Her power is her shots: none are left, and nothing beats.
		FBeating{"mercedes", CaseOf("mercedes", "shoots till none are left"), {}}};
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	for (const FBeating& Each : Told)
	{
		INFO(Each.Who);
		FAlone Alone(Arts.Find(), Tests::MakerOf(Each.Who));
		Tests::SetWords(Alone.Flags, "");
		FHeard Heard;
		Alone.World.Fight = &Heard;
		for (const FPadState& Pad : Tests::Script(Each.Script))
		{
			Alone.Step(Pad);
			++Heard.Step;
		}
		CHECK(Heard.Beats == Each.Beats);
	}
}

TEST_CASE("Classic's players move, strike and tire in every step as the original's", "[Simulation][ClassicPlayer][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	for (const Tests::FClassicPlayerCase& Case : Tests::ClassicPlayerCases)
	{
		INFO(Case.Who << ", " << Case.Name);
		FAlone Alone(Arts.Find(), Tests::MakerOf(Case.Who));
		Alone.Take(std::string(Case.Words));
		std::string Told;
		for (const FPadState& Pad : Tests::Script(std::string(Case.Script)))
		{
			Alone.Step(Pad);
			Told += Alone.Tell() + '\n';
		}
		CHECK(FSha1::ToHex(FSha1::Hash({reinterpret_cast<const uint8*>(Told.data()), Told.size()})).substr(0, 16) == Case.Digest);
	}
}

TEST_CASE("A script of one of Classic's players told step by step", "[.][ClassicPlayerTrace][GameData]")
{
	const std::optional<std::string> Told = Tests::EnvironmentValue("PSYPHER_CLASSIC_SCRIPT");
	if (!Told) { Tests::SkipTest("no script in PSYPHER_CLASSIC_SCRIPT"); }
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	FAlone Alone(Arts.Find(), Tests::MakerOf(Tests::EnvironmentValue("PSYPHER_CLASSIC_WHO").value_or("")));
	if (const std::optional<std::string> Words = Tests::EnvironmentValue("PSYPHER_CLASSIC_WORDS")) { Alone.Take(*Words); }
	std::size_t Index = 0;
	for (const FPadState& Pad : Tests::Script(*Told))
	{
		Alone.Step(Pad);
		std::printf("%zu %s\n", Index++, Alone.Tell().c_str());
	}
}
