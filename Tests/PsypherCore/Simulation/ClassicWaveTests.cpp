#include "Foundation/Sha1.h"
#include "Simulation/Classic/ClassicWaves.h"
#include "Support/ClassicEncounter.h"
#include "Support/ClassicWaveCases.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	std::vector<FClassicComing> WaveOf(const std::string& Text)
	{
		std::vector<FClassicComing> Wave;
		std::istringstream Entries(Text);
		for (std::string Entry; Entries >> Entry;)
		{
			std::array<int32, 5> Parts{};
			std::istringstream Each(Entry);
			for (int32& Part : Parts)
			{
				std::string One;
				std::getline(Each, One, ':');
				Part = std::stoi(One, nullptr, 0);
			}
			const auto [Kind, Count, How, Variant, Rank] = Parts;
			Wave.push_back({static_cast<uint16>(Kind), Count, static_cast<FClassicFoe::EComes>(How), Variant, static_cast<FClassicComing::ERank>(Rank)});
		}
		return Wave;
	}

	std::optional<FClassicSending> SendingOf(const std::string& Text)
	{
		std::istringstream Parts(Text);
		std::string Kind;
		if (!(Parts >> Kind)) { return std::nullopt; }
		FClassicSending Sending;
		int32 Flags = 0;
		Sending.Kind = static_cast<uint16>(std::stoi(Kind, nullptr, 0));
		Parts >> Sending.Variants[0] >> Sending.Variants[1] >> Sending.All >> Sending.Lot >> Sending.AtOnce >> Sending.First >> Sending.Between
			>> Sending.Each >> Flags;
		Sending.bFirstWaits = (Flags & 1) != 0;
		Sending.bGoesWhenDone = (Flags & 16) != 0;
		for (int32 Form = 0; Parts >> Form;)
		{
			FClassicShape Shape;
			Shape.Form = Form == 7 ? FClassicShape::EForm::Player : Form == 4 ? FClassicShape::EForm::Row : FClassicShape::EForm::Circle;
			Parts >> Shape.bSpeed >> Shape.Numbers[0] >> Shape.Numbers[1] >> Shape.Numbers[2];
			Sending.Shapes.push_back(Shape);
		}
		return Sending;
	}

	/** What the waves' test and its trace play: each step told. */
	template <typename FTell>
	void Play(Tests::FClassicArtOf& Arts, const std::string& Wave, const std::string& Generator, const std::string& Script, const std::string& Words,
		std::array<int32, 2> Levels, int32 Level, FTell&& Tell)
	{
		Tests::FEncounter Encounter(Arts.Find(), Words, {0, 0}, 0, 0.0f, Levels);
		Encounter.World.Level = Level;
		std::array<int32, 3> Back{};
		if (std::istringstream(Wave).ignore(5) >> Back[0]; Wave.starts_with("back:"))
		{
			char Mark = 0;
			std::istringstream(Wave.substr(5)) >> Back[0] >> Mark >> Back[1] >> Mark >> Back[2];
			for (int32 Drawn = 0; Drawn < Back[2]; ++Drawn) { (void)Encounter.World.Luck.Next(); }
			const int32 Was = std::exchange(Encounter.World.Area, Back[0]);
			SendClassicParty(Encounter.World, Encounter.Flags, ClassicPartyBack(Encounter.World, Back[1]));
			Encounter.World.Area = Was;
		}
		else { SendClassicWave(Encounter.World, Encounter.Flags, WaveOf(Wave)); }
		if (const std::optional<FClassicSending> Sending = SendingOf(Generator))
		{
			FClassicActor& Sends = Encounter.World.Add(std::make_unique<FClassicGenerator>(Encounter.World, Encounter.Flags, *Sending));
			Sends.Place = {0.0f, -200.0f};
			Sends.Name = "gen1";
		}
		Encounter.Play(Script, [&](int32 Index) { Tell(Index, "left=" + std::to_string(ClassicFoesLeft(Encounter.World)) + ' ' + Encounter.Line()); });
	}
}

TEST_CASE("One of Classic's waves against Gwendolyn told step by step", "[.][ClassicWaveTrace][GameData]")
{
	const auto Asked = [](const char* Name, const char* Else) { return Tests::EnvironmentValue(Name).value_or(Else); };
	const std::string Script = Asked("PSYPHER_CLASSIC_SCRIPT", "");
	if (Script.empty()) { Tests::SkipTest("no script in PSYPHER_CLASSIC_SCRIPT"); }
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	std::array<int32, 2> Levels{};
	std::istringstream(Asked("PSYPHER_CLASSIC_LEVELS", "0 0")) >> Levels[0] >> Levels[1];
	Play(Arts, Asked("PSYPHER_CLASSIC_WAVE", ""), Asked("PSYPHER_CLASSIC_GENERATOR", ""), Script, Asked("PSYPHER_CLASSIC_WORDS", ""), Levels,
		std::stoi(Asked("PSYPHER_CLASSIC_LEVEL", "0")), [](int32 Index, const std::string& Line) { std::printf("%d %s\n", Index, Line.c_str()); });
}

TEST_CASE("Classic's waves and generators send their foes as the original's", "[Simulation][ClassicFoes][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	for (const Tests::FClassicWaveCase& Case : Tests::ClassicWaveCases)
	{
		INFO(Case.Name);
		std::string Told;
		Play(Arts, std::string(Case.Wave), std::string(Case.Generator), std::string(Case.Script), std::string(Case.Words), Case.Levels, Case.Level,
			[&Told](int32, const std::string& Line) { Told += Line + '\n'; });
		CHECK(FSha1::ToHex(FSha1::Hash({reinterpret_cast<const uint8*>(Told.data()), Told.size()})).substr(0, 16) == Case.Digest);
	}
}

TEST_CASE("Any of a battle's waves is chosen by chance and the time gone by", "[Simulation][ClassicFoes]")
{
	FClassicWorld World;
	CHECK(ChooseClassicWave(World, 2, 4) == 2);
	FLibraryRand Same = World.Random;
	World.Frame = 5;
	const uint32 Drawn = static_cast<uint32>(Same.Next()) + 5;
	CHECK(ChooseClassicWave(World, -1, 4) == Drawn % 4);
	CHECK(World.Random.Next() == Same.Next());
}
