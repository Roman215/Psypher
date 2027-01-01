#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicWaves.h"
#include "Support/ClassicEncounter.h"
#include "Support/ClassicFixture.h"
#include "Support/GameFiles.h"

#include <algorithm>
#include <cmath>

using namespace Psypher;
using namespace Psypher::Simulation;
using Tests::FEncounter;

namespace
{
	/** Of the game's tables: three onions for certain; an onion now and then and one turnip for certain; and those there are. */
	constexpr int32 ThreeOnions = 12, Turnip = 10, Tables = 13;
	constexpr uint16 Onion = 0x14;

	int32 Mandragoras(const FClassicWorld& World) { return ClassicFoesOf(World, ClassicFoeKinds::Mandragora); }

	FClassicItem* ItemOf(const FClassicWorld& World)
	{
		for (const auto& Each : World.Actors())
		{
			if (FClassicItem* const Item = Each->AsItem()) { return Item; }
		}
		return nullptr;
	}
}

TEST_CASE("Classic's mandragoras are hidden in the ground as a table of the game's has them", "[Simulation][ClassicFoes][ClassicMandragoras]")
{
	Tests::FClassicFixture Fixture;
	FClassicWorld& World = Fixture.World;
	FClassicFlags Flags;
	Flags.SetWord(ClassicWord::AnyMandragora, 1);
	FLibraryRand Drawn = World.Random;
	FMersenneTwister Shared = World.Shared;

	for (const int32 None : {-1, 0, Tables + 1}) { PlaceClassicMandragoras(World, Flags, None, false); }
	CHECK(World.Actors().empty());

	// As the table tells them, nothing is drawn of what the whole game shares.
	PlaceClassicMandragoras(World, Flags, ThreeOnions, true);
	REQUIRE(Mandragoras(World) == 3);
	for (const auto& Each : World.Actors())
	{
		Drawn.Next();
		CHECK(Each->Place[0] == static_cast<float>((Drawn.Next() & 0x1FF) * 4000) / 512.0f);
	}
	CHECK(FMersenneTwister(World.Shared).Next() == FMersenneTwister(Shared).Next());

	// By the option each may be of any sort.
	PlaceClassicMandragoras(World, Flags, ThreeOnions, false);
	CHECK(Mandragoras(World) == 6);
	for (int32 Each = 0; Each < 3; ++Each) { Shared.Next(); }
	CHECK(FMersenneTwister(World.Shared).Next() == FMersenneTwister(Shared).Next());

	Flags.SetWord(ClassicWord::AnyMandragora, 0);
	PlaceClassicMandragoras(World, Flags, Turnip, false);
	const int32 All = Mandragoras(World);
	CHECK((7 <= All && All <= 9));
	CHECK(FMersenneTwister(World.Shared).Next() == Shared.Next());

	// They are out of sight, and nobody has to beat them.
	Fixture.Step(2);
	CHECK(std::ranges::all_of(World.Actors(), [](const auto& Each) { return Each->bHidden; }));
	CHECK(ClassicFoesLeft(World) == 0);
}

TEST_CASE("In a Classic lesson a mandragora comes out only at the fourth leap, and is struck into what it is", "[Simulation][ClassicLessons][ClassicMandragoras][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	FEncounter Encounter(Arts.Find(), "", {ClassicFoeKinds::Mandragora, 0}, 0, 150.0f, {0, 0});
	const auto Nothing = [](int32) {};
	FClassicLessons Lessons;
	Encounter.World.Lessons = &Lessons;
	Encounter.Play("2", Nothing);
	Encounter.Her->Place[0] = Encounter.Who(1)->Place[0];
	Lessons.HoldBack(ClassicHeld::Mandragora);
	Lessons.Wait(ClassicLesson::DigsOut);
	Encounter.Play("20", Nothing);
	for (int32 Leap = 1; Leap <= 4; ++Leap)
	{
		INFO(Leap);
		CHECK_FALSE(Lessons.IsDone());
		CHECK(Encounter.Who(1)->bHidden);
		Encounter.Play("3:X 70", Nothing);
	}
	CHECK(Lessons.IsDone());
	CHECK_FALSE(Encounter.Who(1)->bHidden);
	CHECK(ItemOf(Encounter.World) == nullptr);

	Lessons.Wait(ClassicLesson::StrikesDugOut);
	constexpr int32 Most = 3000;
	for (int32 Step = 0; Step < Most && Encounter.Who(1) != nullptr; ++Step)
	{
		const float Off = Encounter.Who(1)->Place[0] - Encounter.Her->Place[0];
		const char* const Way = Off < 0.0f ? "L" : "R";
		Encounter.Play(std::abs(Off) < 80.0f && Step % 10 < 3 ? std::string("1:S") : std::string("1:") + Way, Nothing);
	}
	REQUIRE(Encounter.Who(1) == nullptr);
	CHECK(Lessons.IsDone());
	const FClassicItem* const Made = ItemOf(Encounter.World);
	REQUIRE(Made != nullptr);
	CHECK(Made->What().Item == Onion);
	CHECK(Lessons.Dropped == Made);
}

TEST_CASE("Where a Classic mandragora is hidden a sign stands over her until she goes, or it comes out", "[Simulation][ClassicMandragoras][GameData]")
{
	struct FTalks final : IClassicTalks
	{
		bool Ready(FClassicActor&, std::string_view, std::string_view, bool) override { return false; }
		uint8 MoodOf(std::string_view) const override { return 0; }
		void PlayTalk() override {}
		void LeaveTalk() override {}
		void ShowPanes(bool) override {}
		void Voice(int32) override {}
		bool IsVoiceReady() const override { return true; }
		void Says(FClassicActor&, const std::array<float, 2>&, int32) override {}
		bool IsVoiced() const override { return false; }
		void Hush() override {}
		void Marks(FClassicActor& Whom) override { Marked = &Whom; }
		void MarksNoMore() override { Marked = nullptr; }

		const FClassicActor* Marked = nullptr;
	};
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto Nothing = [](int32) {};
	const auto Meet = [&](bool bMarks)
	{
		FEncounter Encounter(Arts.Find(), "", {ClassicFoeKinds::Mandragora, 0}, 1, 150.0f, {0, 0});
		Encounter.Flags.SetWord(ClassicWord::MarksHidden, bMarks ? 1 : 0);
		FTalks Talks;
		Encounter.World.Talks = &Talks;
		Encounter.Play("20", Nothing);
		CHECK(Talks.Marked == nullptr);
		Encounter.Her->Place[0] += 100.0f;
		Encounter.Play("5", Nothing);
		CHECK(Talks.Marked == (bMarks ? Encounter.Her : nullptr));
		Encounter.Her->Place[0] -= 100.0f;
		Encounter.Play("5", Nothing);
		CHECK(Talks.Marked == nullptr);
		Encounter.Her->Place[0] += 100.0f;
		Encounter.Play("5", Nothing);
		CHECK(Talks.Marked == (bMarks ? Encounter.Her : nullptr));
		// She is off the ground, and it is out as she comes down.
		Encounter.Play("3:X 70", Nothing);
		CHECK(Talks.Marked == nullptr);
		CHECK_FALSE(Encounter.Who(1)->bHidden);
	};
	Meet(true);
	Meet(false);
}
