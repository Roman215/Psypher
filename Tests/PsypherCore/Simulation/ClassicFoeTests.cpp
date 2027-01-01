#include "Foundation/Sha1.h"
#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Support/ClassicEncounter.h"
#include "Support/ClassicFoeCases.h"
#include "Support/ClassicQuietFight.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"

#include <set>

using namespace Psypher;
using namespace Psypher::Simulation;
using Tests::FEncounter;

TEST_CASE("One of Classic's foes against Gwendolyn told step by step", "[.][ClassicFoeTrace][GameData]")
{
	const auto Asked = [](const char* Name, const char* Else) { return Tests::EnvironmentValue(Name).value_or(Else); };
	const std::string Script = Asked("PSYPHER_CLASSIC_SCRIPT", "");
	if (Script.empty()) { Tests::SkipTest("no script in PSYPHER_CLASSIC_SCRIPT"); }
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	std::array<int32, 2> Levels{};
	std::array<int32, 4> Foe{};
	std::istringstream(Asked("PSYPHER_CLASSIC_LEVELS", "0 0")) >> Levels[0] >> Levels[1];
	std::istringstream(Asked("PSYPHER_CLASSIC_FOE", "30 0 0 0")) >> Foe[0] >> Foe[1] >> Foe[2] >> Foe[3];
	FEncounter Encounter(Arts.Find(), Asked("PSYPHER_CLASSIC_WORDS", ""), {static_cast<uint16>(Foe[0]), static_cast<uint16>(Foe[2]), static_cast<uint16>(Foe[3])}, Foe[1],
		std::stof(Asked("PSYPHER_CLASSIC_APART", "200")), Levels, Asked("PSYPHER_CLASSIC_WHO", ""));
	Encounter.AilsComing(Asked("PSYPHER_CLASSIC_AILS", ""));
	Encounter.Play(Script, [&Encounter](int32 Index)
	{
		FLibraryRand Next = Encounter.World.Random;
		std::printf("%d %s\nnext %u\n", Index, Encounter.Line().c_str(), Next.Next());
		if (!Tests::EnvironmentValue("PSYPHER_CLASSIC_BOXES")) { return; }
		for (const auto& Each : Encounter.World.Actors())
		{
			const FSprite& Sprite = Each->Picture.Sprite;
			std::printf("boxes");
			for (std::size_t Box = 0; Box < Sprite.BoxesUsed && Box < Sprite.Boxes.size(); ++Box)
			{
				const FSpriteBoxResult& It = Sprite.Boxes[Box];
				if (Sprite.Tracks.size() <= It.Track) { continue; }
				const FClassicOutline Laid = FClassicOutline::Of(It, Sprite.Tracks[It.Track].World);
				std::printf(" %x:%g,%g,%g,%g", It.Box.Kind, Laid.Span[0], Laid.Span[1], Laid.Span[2], Laid.Span[3]);
			}
			std::printf("\n");
		}
	});
}

TEST_CASE("Phozons fill the stone of Classic's player and bring her strength to its next levels", "[Simulation][ClassicFoes][GameData]")
{
	struct FTold final : Tests::FQuietFight
	{
		void Said(int32 Message) override { Messages.push_back(Message); }
		void Grew(const FClassicPlayer& Who, bool) override { Levels.push_back(Who.StrengthLevel()); }

		std::vector<int32> Messages, Levels;
	};
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	FEncounter Encounter(Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
	FTold Told;
	Encounter.World.Fight = &Told;
	FClassicPlayer& Her = *Encounter.Her;
	CHECK(Her.MostStock() == 100);
	for (int32 Taken = 0; Taken < 9; ++Taken) { Her.TakePhozon({0.0f, 0.0f}); }
	CHECK(Her.Stock() == 90);
	CHECK(Her.Experience() == 90);
	CHECK(Told.Levels == std::vector{1});
	CHECK(Told.Messages.empty());
	// One glint is all that comes of so many at once.
	CHECK(Encounter.World.Glints.size() == 1);

	// A hundred is told of once; what would go over what it holds is lost.
	for (int32 Taken = 0; Taken < 3; ++Taken) { Her.TakePhozon({0.0f, 0.0f}); }
	CHECK(Her.Stock() == 100);
	CHECK(Told.Messages == std::vector{0x745});

	// Her stone looks another way from the eleventh level on.
	Encounter.World.Richness = 300;
	Told.Levels.clear();
	Told.Messages.clear();
	Her.TakePhozon({0.0f, 0.0f});
	CHECK(Her.StrengthLevel() == 10);
	CHECK(Told.Levels.size() == 9);
	CHECK(Told.Messages == std::vector{0x72E});
	CHECK(Her.MostStock() == 300);
}

TEST_CASE("What Classic's foes let go of goes once it is out of sight, or never comes there", "[Simulation][ClassicFoes][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto Nothing = [](int32) {};

	SECTION("A bee that flies off")
	{
		constexpr uint8 FliesOff = 6;
		constexpr int32 TheBee = 2, Most = 3000;
		FEncounter Encounter(Arts.Find(), "", {ClassicFoeKinds::Beehive, ClassicFoeKinds::Bee}, 0, 200.0f, {0, 0});
		bool bUnseen = false;
		Encounter.World.IsOutOfSight = [&bUnseen](const std::array<float, 4>&) { return bUnseen; };
		for (int32 Step = 0; Step < Most && Encounter.Who(TheBee) != nullptr && Encounter.Who(TheBee)->State() != FliesOff; ++Step) { Encounter.Play("1", Nothing); }
		REQUIRE(Encounter.Who(TheBee) != nullptr);
		Encounter.Play("120", Nothing);
		REQUIRE(Encounter.Who(TheBee) != nullptr);
		bUnseen = true;
		// It is gone in the step after it was drawn there.
		Encounter.Play("1", Nothing);
		CHECK(Encounter.Who(TheBee) != nullptr);
		Encounter.Play("1", Nothing);
		CHECK(Encounter.Who(TheBee) == nullptr);
	}

	SECTION("The pieces of an ooze")
	{
		const auto Parted = [&](bool bUnseen)
		{
			FEncounter Encounter(Arts.Find(), "", {ClassicFoeKinds::Ooze, 0}, 0, 200.0f, {0, 0});
			Encounter.World.IsOutOfSight = [bUnseen](const std::array<float, 4>&) { return bUnseen; };
			Encounter.Play("5", Nothing);
			Encounter.Who(1)->HaveLife(0);
			Encounter.Who(1)->Wilt();
			Encounter.Play("3", Nothing);
			return ClassicOozesAbout(Encounter.World);
		};
		CHECK(Parted(false) == 4);
		CHECK(Parted(true) == 1);
	}
}

TEST_CASE("Of Classic's foes a bee and a piece of an ooze show nothing of their life", "[Simulation][ClassicFoes][GameData]")
{
	constexpr int32 Whole = 0, Piece = 4;
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto Shows = [&](uint16 Kind, int32 Variant)
	{
		return FEncounter(Arts.Find(), "", {Kind, 0}, Variant, 200.0f, {20, 0}).Who(1)->ShowsLife();
	};
	CHECK(Shows(ClassicFoeKinds::Beehive, Whole));
	CHECK_FALSE(Shows(ClassicFoeKinds::Bee, Whole));
	CHECK(Shows(ClassicFoeKinds::Ooze, Whole));
	CHECK_FALSE(Shows(ClassicFoeKinds::Ooze, Piece));
}

TEST_CASE("A blow on some of Classic's foes is heard as theirs, whatever strikes them", "[Simulation][ClassicFoes][GameData]")
{
	struct FHeard final : IClassicSounds
	{
		void Play(int32) override {}
		void PlayOf(FClassicActor&, int32 Number) override { Numbers.insert(Number); }
		void PlayOf(FClassicPicture&, const std::array<float, 2>&, int32) override {}
		void Stop(uint64) override {}
		void Stop(uint64, int32) override {}
		void EndLoops(uint64) override {}

		std::set<int32> Numbers;
	};
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto StrikesAt = [&](uint16 Kind, int32 Variant, const std::string& Script, const std::string& Ails, const std::string& Who, float Apart)
	{
		FEncounter Encounter(Arts.Find(), "", {Kind, 0}, Variant, Apart, {0, 60}, Who);
		FHeard Heard;
		Encounter.World.Sounds = &Heard;
		Encounter.AilsComing(Ails);
		Encounter.Play(Script, [](int32) {});
		Encounter.World.Sounds = nullptr;
		return Heard.Numbers;
	};
	constexpr int32 OfOoze = 0x10E, OfTentacle = 0x271, FirstOfWeapons = 0xF0, LastOfWeapons = 0xF5;
	const std::set<int32> OnOoze = StrikesAt(ClassicFoeKinds::Ooze, 0, "20 3:S 40 3:S 40 3:S 40", "", "", 80.0f);
	CHECK(OnOoze.contains(OfOoze));
	CHECK(std::ranges::none_of(OnOoze, [](int32 Each) { return FirstOfWeapons <= Each && Each <= LastOfWeapons; }));
	CHECK(StrikesAt(ClassicFoeKinds::Cauldron, 0, "#9573:1200", "10:2:101:0", "velvet", 150.0f).contains(OfTentacle));
}

TEST_CASE("The Cauldron's eye draws phozons beside itself as it looks to the right, or into itself where that is mended", "[Simulation][ClassicFoes][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	FEncounter Encounter(Arts.Find(), "", {ClassicFoeKinds::Cauldron, 0}, 0, 900.0f, {0, 0}, "velvet");
	constexpr int32 TheEye = 2;
	int32 ToTheLeft = 0, ToTheRight = 0;
	std::optional<FClassicActor::FPoint> Drawn;
	Encounter.Play("1500", [&](int32)
	{
		FClassicCharacter& Eye = *Encounter.Who(TheEye);
		// It draws them to where its pupil was as the step began.
		const std::optional<FClassicActor::FPoint> Pupil = std::exchange(Drawn, Eye.MarkedPoint());
		if (!Eye.bDrawsPhozons || !Pupil) { return; }
		const auto Beside = [&] { return std::fabs(Eye.PhozonsGoTo()[0] - (*Pupil)[0]); };
		Encounter.World.Mends.bPhozonsMeetEye = true;
		CHECK(Beside() < 1.0f);
		Encounter.World.Mends.bPhozonsMeetEye = false;
		(Eye.Side < 0.0f ? ToTheRight : ToTheLeft) += 1;
		if (Eye.Side < 0.0f) { CHECK(100.0f < Beside()); }
		else { CHECK(Beside() < 1.0f); }
	});
	CHECK(0 < ToTheLeft);
	CHECK(0 < ToTheRight);
}

TEST_CASE("A fist of Classic's Onyx that is struck back goes through him, or strikes him where that is mended", "[Simulation][ClassicFoes][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto Loses = [&](bool bMended)
	{
		constexpr std::array<int16, 2> Flying{0x26, 0x27};
		// It goes harmless for a while first.
		constexpr float Before = 1500.0f;
		FEncounter Encounter(Arts.Find(), "", {ClassicFoeKinds::Onyx, 0}, 0, 700.0f, {60, 40});
		Encounter.World.Mends.bFistsStrikeBack = bMended;
		constexpr uint8 LetsAllGo = 5;
		Encounter.Play("20", [](int32) {});
		Encounter.Who(1)->SetState(LetsAllGo);
		FClassicCharacter* Fist = nullptr;
		for (int32 Step = 0; Step < 3000 && Fist == nullptr; ++Step)
		{
			Encounter.Play("1", [](int32) {});
			for (const auto& Each : Encounter.World.Actors())
			{
				if (std::ranges::find(Flying, Each->Animation()) != Flying.end() && Each->AsCharacter() != nullptr
					&& Each->AsCharacter()->AsFoe()->Kind() == ClassicFoeKinds::OnyxThing) { Fist = Each->AsCharacter(); }
			}
		}
		REQUIRE(Fist != nullptr);
		FClassicCharacter& He = *Encounter.Who(1);
		Encounter.Her->Place[0] = He.Place[0] - 3000.0f;
		// What it laid beside him in the step before it is struck would meet him at once.
		Fist->Place = {He.Place[0] - Fist->Side * Before, He.Middle()[1]};
		Encounter.Play("1", [](int32) {});
		Fist->HaveLife(Fist->MostLife(), 0);
		Fist->Wilt();
		const int32 Life = He.Life();
		Encounter.Play("200", [](int32) {});
		return Life - He.Life();
	};
	CHECK(Loses(false) == 0);
	CHECK(0 < Loses(true));
}

TEST_CASE("The aura of Classic's Oswald, as he is fought, comes at once, or grows and fades where that is mended", "[Simulation][ClassicFoes][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const auto Brightness = [&](bool bMended)
	{
		constexpr uint8 CallsUpRage = 3;
		FEncounter Encounter(Arts.Find(), "", {ClassicFoeKinds::Oswald, 0}, 0, 600.0f, {0, 0});
		Encounter.World.Mends.bAuraGrows = bMended;
		std::set<uint8> Seen;
		Encounter.Play("60", [](int32) {});
		Encounter.Who(1)->SetState(CallsUpRage);
		Encounter.Play("300", [&](int32)
		{
			const FClassicPicture& Aura = *Encounter.Who(1)->Under()[0];
			if (Aura.Sprite.Set != nullptr && Aura.Sprite.Colours[0].A != 0) { Seen.insert(Aura.Sprite.Colours[0].A); }
		});
		return Seen.size();
	};
	CHECK(Brightness(false) == 1);
	CHECK(20 < Brightness(true));
}

TEST_CASE("The attacks of Classic's Leavanthan go on while the game is paused, or wait where that is mended", "[Simulation][ClassicFoes][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	// All that is told of a fight, with it held for a while every now and then.
	const auto Tell = [&](bool bMended, int32 Held)
	{
		constexpr int32 Times = 20;
		FEncounter Encounter(Arts.Find(), "", {ClassicFoeKinds::Leavanthan, 0}, 0, 3.0f, {30, 20});
		Encounter.World.Mends.bAttacksWait = bMended;
		std::string Told;
		for (int32 Time = 0; Time < Times; ++Time)
		{
			Encounter.Play("100", [&](int32) { Told += Encounter.Line() + '\n'; });
			for (int32 Step = 0; Step < Held; ++Step)
			{
				Encounter.World.Step(true);
				Encounter.World.Settle(true);
				Encounter.World.Show(true);
			}
		}
		return Told;
	};
	const std::string Unheld = Tell(false, 0);
	CHECK(Tell(true, 0) == Unheld);
	CHECK(Tell(true, 40) == Unheld);
	CHECK(Tell(false, 40) != Unheld);
}

TEST_CASE("Classic's foes go about, strike, guard and fall in every step as the original's", "[Simulation][ClassicFoes][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	for (const Tests::FClassicFoeCase& Case : Tests::ClassicFoeCases)
	{
		INFO(Case.Name);
		FEncounter Encounter(Arts.Find(), std::string(Case.Words), Case.Kinds, Case.Variant, Case.Apart, Case.Levels, Case.Who);
		Encounter.AilsComing(std::string(Case.Ails));
		std::string Told;
		Encounter.Play(std::string(Case.Script), [&](int32) { Told += Encounter.Line() + '\n'; });
		CHECK(FSha1::ToHex(FSha1::Hash({reinterpret_cast<const uint8*>(Told.data()), Told.size()})).substr(0, 16) == Case.Digest);
	}
}
