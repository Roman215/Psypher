#include "Sound/ClassicSoundNumbers.h"
#include "Sound/SoundNumbers.h"
#include "Sound/StageMusic.h"

#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Support/Outcome.h"
#include "Support/SoundNumberDigests.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <cctype>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::SoundNumbers;
using namespace Psypher::Tests;

namespace
{
	constexpr std::array<int32, 8> Characters = {-1, 2, 3, 25, 32, 33, 0, 7};
	constexpr std::array<int32, 8> Grounds = {-1, 0, 1, 2, 3, 4, 5, 6};
	constexpr std::array<int32, 8> Kinds = {-1, 0, 1, 2, 3, 4, 5, 6};

	std::vector<int32> RefinedNumbers()
	{
		std::vector<int32> Numbers = {-1};
		for (int32 Number = 0; Number < 743; ++Number)
		{
			Numbers.push_back(Number);
		}
		Numbers.push_back(743);
		Numbers.push_back(1000);
		return Numbers;
	}

	std::vector<std::string> StageNames()
	{
		std::vector<std::string> Names;
		for (uint32 Index = 0; Index < StageSoundCount(); ++Index)
		{
			Names.emplace_back(StageSoundRound(Index));
		}
		std::vector<std::string> Out = Names;
		for (const std::string& Name : Names)
		{
			std::string Lower = Name;
			for (char& Letter : Lower)
			{
				Letter = static_cast<char>(std::tolower(static_cast<unsigned char>(Letter)));
			}
			Out.push_back(Lower);
		}
		for (const std::string& Name : Names)
		{
			if (Name.size() <= 11)
			{
				Out.push_back("a/" + Name + ".x");
			}
		}
		for (const std::string& Name : Names)
		{
			if (Name.size() <= 13)
			{
				Out.push_back("b\\" + Name);
			}
		}
		for (const char* Unknown : {"", "AREA99_99", "DEFAULT", "AREA58_A_022", "area01_00_r.", "-AREA01_01", "AREA01_01/"})
		{
			Out.emplace_back(Unknown);
		}
		return Out;
	}

	std::vector<FClassicSoundSet> ClassicSets()
	{
		std::vector<FClassicSoundSet> Sets;
		for (int32 Ground = -1; Ground < 19; ++Ground)
		{
			Sets.push_back({true, Ground, "S_DEFAULT.DAT", false, 0, "GWENDLYN.DAT"});
		}
		for (const char* Floors : {"S_DEFAULT.DAT", "S_HARD.DAT", "S_SNOW.DAT", "S_WATER.DAT", "S_GRASS.DAT",
			"S_STAGE1.DAT", "S_OTHER.DAT", ""})
		{
			Sets.push_back({false, 0, Floors, false, 0, "GWENDLYN.DAT"});
		}
		for (int32 Character = 0; Character < 91; ++Character)
		{
			Sets.push_back({false, 0, "S_DEFAULT.DAT", true, Character, "GWENDLYN.DAT"});
		}
		for (const char* CharacterSet : {"GWENDLYN.DAT", "POOKA01.DAT", "MERCEDES.DAT", "OSWALD.DAT", "VELBET.DAT",
			"OTHER.DAT"})
		{
			Sets.push_back({false, 0, "S_DEFAULT.DAT", false, 0, CharacterSet});
		}
		return Sets;
	}

	std::vector<float> Distances()
	{
		std::vector<float> Out = {-10.0f, 0.0f, 50.0f, 99.99f, 100.0f, 100.0001f, 299.5f, 300.0f, 1499.9f, 1500.0f,
			1500.5f, 1e9f};
		for (int32 Step = 0; Step < 560; ++Step)
		{
			Out.push_back(static_cast<float>(3.7 * Step));
		}
		return Out;
	}

	std::string AlternativeDigest(Simulation::ELibraryRand Rule)
	{
		Simulation::FLibraryRand Rand(Rule);
		FOutcome Out;
		for (const int32 Count : {0, 1, 7, 12345, -5})
		{
			for (const int32 Number : {79, 80, 81, 82, 1, 155, 157, 367, 370, 586, 587, 588, 589, 479, 483, 999, 0})
			{
				Out.U32(static_cast<uint32>(ClassicAlternative(Number, Rand, Count)));
			}
		}
		return Out.Digest();
	}

	std::string DistanceDigest(Simulation::EMultiplyAdd Rule)
	{
		FOutcome Out;
		for (const float Distance : Distances())
		{
			const FDistanceShare Share = ClassicDistanceShare(Distance, Rule);
			Out.U32(Simulation::FloatBits(Share.Volume));
			Out.U32(Simulation::FloatBits(Share.Pan));
		}
		return Out.Digest();
	}

	std::string EasedDigest(Simulation::EMultiplyAdd Rule)
	{
		struct FMove
		{
			int32 Start, End, EaseIn, EaseOut;
		};
		constexpr std::array<FMove, 12> Moves = {{{0, 60, 0, 0}, {0, 60, 10, 0}, {0, 60, 0, 10}, {0, 60, 20, 20},
			{5, 30, 3, 7}, {0, 10, 6, 6}, {0, 100, 30, 50}, {-10, 10, 4, 0}, {0, 7, 0, 7}, {3, 3, 0, 0}, {0, 9, 4, 4},
			{2, 41, 13, 17}}};
		FOutcome Out;
		for (const FMove& Move : Moves)
		{
			for (int32 Time = Move.Start - 2; Time < Move.End + 3; ++Time)
			{
				Out.U32(Simulation::FloatBits(Simulation::EasedProgress(Time, Move.Start, Move.End, Move.EaseIn,
					Move.EaseOut, Rule)));
			}
		}
		return Out.Digest();
	}
}

TEST_CASE("The Refined mode's sound numbers give the original's cues", "[Sound]")
{
	FOutcome Out;
	for (const int32 Number : RefinedNumbers())
	{
		for (const int32 Character : Characters)
		{
			for (const int32 Ground : Grounds)
			{
				Out.U32(static_cast<uint32>(RefinedCue(Number, Character, Ground, 0, -1)));
			}
		}
		for (const int32 Kind : Kinds)
		{
			for (const int32 Special : {-1, 0})
			{
				Out.U32(static_cast<uint32>(RefinedCue(Number, -1, -1, Kind, Special)));
			}
		}
	}
	CHECK(Out.Digest() == SoundNumberDigests::Refined);

	FOutcome Specials;
	for (int32 Number = -1; Number < 746; ++Number)
	{
		Specials.U32(static_cast<uint32>(SpecialCue(Number, 0)));
	}
	CHECK(Specials.Digest() == SoundNumberDigests::Special);

	FOutcome Steps;
	for (const int32 Step : {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11})
	{
		for (const int32 Number : {0, 1, 19, 30, 31, 53, 61, 68, 137, 389, 739, 742, 743, 110167, 120400, 501, 201, -1})
		{
			for (const int32 Character : {-1, 2, 3, 25, 33})
			{
				for (const int32 Ground : {-1, 0, 3, 5})
				{
					for (const bool bEnglish : {false, true})
					{
						Steps.U32(static_cast<uint32>(RefinedStepCue(Number, Character, Ground, static_cast<uint32>(Step),
							bEnglish)));
					}
				}
			}
		}
	}
	CHECK(Steps.Digest() == SoundNumberDigests::Step);

	FOutcome VoiceCues;
	for (int32 Number = -3; Number < 481; ++Number)
	{
		VoiceCues.U32(static_cast<uint32>(VoiceCue(Number)));
	}
	CHECK(VoiceCues.Digest() == SoundNumberDigests::Voice);
}

TEST_CASE("The Refined rounds' music and snapshots are found as the original finds them", "[Sound]")
{
	REQUIRE(StageSoundCount() == 510);
	FOutcome Out;
	for (const std::string& Name : StageNames())
	{
		FStageSound Sound;
		if (!FindStageSound(Name, Sound))
		{
			Out.U32(0);
			continue;
		}
		Out.U32(1);
		Out.U32(static_cast<uint32>(Sound.Music));
		for (const char Letter : Sound.Snapshot)
		{
			Out.U8(static_cast<uint8>(Letter));
		}
		Out.U8(0);
	}
	CHECK(Out.Digest() == SoundNumberDigests::Stage);

	// The table's one row out of order: the game's search by halves never finds it.
	FStageSound Sound;
	CHECK_FALSE(FindStageSound("AREA58_A_022", Sound));
	REQUIRE(FindStageSound("Stage\\Volkenon\\Area58_a_02_R.osb", Sound));
	CHECK(Sound.Music == 111);
	CHECK(Sound.Snapshot == "TYPE4");
}

TEST_CASE("Each of the last battles has a music of its own, the last another when all are in the right order", "[Sound][LastBattles]")
{
	constexpr std::array<int32, 5> Cues{0x16, 0x10, 0x0F, 0x1A, 0x1B};
	FStageMusicPlace Place;
	Place.Round = 11;
	Place.bBattleground = true;
	for (int32 Battle = 1; Battle <= 5; ++Battle)
	{
		Place.Chapter = Battle;
		for (Place.Character = 0; Place.Character < 5; ++Place.Character)
		{
			for (const bool bRightOrder : {false, true})
			{
				Place.bRightOrder = bRightOrder;
				const FStageMusicChoice Choice = ChooseStageMusic(Place, {true, 27});
				CHECK(Choice.Cue == (Battle == 5 && bRightOrder ? 4 : Cues[static_cast<std::size_t>(Battle - 1)]));
				CHECK_FALSE(Choice.bContinues);
			}
		}
	}
}

TEST_CASE("In Classic's style an area has one music, and its last chapter none of its own", "[Sound]")
{
	constexpr std::array<int32, 8> Themes{12, 8, 6, 7, 10, 9, 5, 14}, AtPeace{37, 33, 31, 32, 35, 34, 30, 36};
	constexpr int32 NoBattle = 0, MiddleBoss = 1, Boss = 2, Peaceful = 3;
	for (FStageMusicPlace Place{.Round = 1, .Chapter = 3}; Place.Round <= 8; ++Place.Round)
	{
		const auto Choose = [&Place](int32 StageBattle, bool bOn, int32 BossType = -1)
		{
			Place.StageBattle = StageBattle;
			return ChooseStageMusic(Place, {bOn, BossType}, EMusicStyle::Classic);
		};
		const std::size_t Round = static_cast<std::size_t>(Place.Round - 1);
		for (const bool bLast : {false, true})
		{
			Place.bLastBattle = bLast;
			for (const bool bOn : {false, true})
			{
				CHECK(Choose(NoBattle, bOn).Cue == Themes[Round]);
				CHECK_FALSE(Choose(NoBattle, bOn).bContinues);
			}
			CHECK(Choose(Peaceful, false).Cue == AtPeace[Round]);
			for (const int32 Type : {-1, 0x2A, 0x2B, 0x38})
			{
				CHECK(Choose(MiddleBoss, true, Type).Cue == 11);
			}
			CHECK(Choose(Boss, true).Cue == (bLast ? 15 : 13));
		}
	}
	// The homes' are the same in both, and the last battles' but for the last out of its order.
	FStageMusicPlace Home{.Round = 1, .Chapter = 4, .bJoinsHome = true};
	CHECK(ChooseStageMusic(Home, {}, EMusicStyle::Classic).Cue == ChooseStageMusic(Home, {}).Cue);
	FStageMusicPlace Last{.Round = 11, .Chapter = 4, .bBattleground = true};
	CHECK(ChooseStageMusic(Last, {true}, EMusicStyle::Classic).Cue == 26);
	Last.Chapter = 5;
	CHECK(ChooseStageMusic(Last, {true}, EMusicStyle::Classic).Cue == 20);
	Last.bRightOrder = true;
	CHECK(ChooseStageMusic(Last, {true}, EMusicStyle::Classic).Cue == 4);
}

TEST_CASE("Classic's battles have Refined's other music, on the way once won and in the last chapter", "[Sound]")
{
	constexpr std::array<int32, 8> Themes{12, 8, 6, 7, 10, 9, 5, 14}, OnTheWay{47, 44, 42, 43, 46, 45, 41, 48};
	for (std::size_t Round = 0; Round < Themes.size(); ++Round)
	{
		CHECK(RefinedMusicFor(Themes[Round], false, false) == Themes[Round]);
		CHECK(RefinedMusicFor(Themes[Round], true, false) == OnTheWay[Round]);
		// As Refined itself has them there.
		FStageMusicPlace Place{.Round = static_cast<int32>(Round) + 1, .Chapter = 7, .bLastBattle = true};
		CHECK(RefinedMusicFor(Themes[Round], true, true) == ChooseStageMusic(Place, {}).Cue);
		CHECK(RefinedMusicFor(Themes[Round], false, true) == ChooseStageMusic(Place, {true}).Cue);
	}
	// A home's, a boss's and a peaceful one's are what they are.
	for (const int32 Other : {13, 15, 11, 30, 19, 0}) { CHECK(RefinedMusicFor(Other, true, true) == Other); }
}

TEST_CASE("The Churning Rift's stages each have their music, its resting ones their area's, a battle won another", "[Sound][BossRush]")
{
	constexpr int32 Resting = 3, Fought = 1, Last = 32, LastNumber = 20;
	FStageMusicPlace Place;
	Place.Round = 10;
	Place.Chapter = 7;
	Place.bBattleground = true;
	Place.StageBattle = Fought;
	constexpr std::array<int32, 13> Cues{0x35, 0x0B, 0x0D, 0x3B, 0x0D, 0x0B, 0x0D, 0x3B, 0x0D, 0x3B, 0x0F, 0x3B, 0x0D};
	for (Place.Stage = 0; Place.Stage < static_cast<int32>(Cues.size()); ++Place.Stage)
	{
		CHECK(ChooseStageMusic(Place, {true, 27}).Cue == Cues[static_cast<std::size_t>(Place.Stage)]);
	}
	Place.Stage = Last;
	Place.StageNumber = LastNumber;
	CHECK(ChooseStageMusic(Place, {true, 40}).Cue == 4);
	Place.bWon = true;
	CHECK(ChooseStageMusic(Place, {}).Cue == 0x1B);

	// Where she rests it sounds as Valentine and as Winterhorn at peace; past the last battle not at all.
	Place.bBattleground = Place.bWon = false;
	Place.StageBattle = Resting;
	Place.Stage = 13;
	Place.StageNumber = 54;
	CHECK(ChooseStageMusic(Place, {}).Cue == 0x25);
	Place.Stage = 27;
	Place.StageNumber = 2;
	CHECK(ChooseStageMusic(Place, {}).Cue == 0x1F);
	Place.Stage = Last + 1;
	Place.StageNumber = 33;
	CHECK(ChooseStageMusic(Place, {}).Cue == -1);
}

TEST_CASE("The Classic mode's records give the original's cues by the floor and the character in play", "[Sound]")
{
	std::vector<int32> Varied;
	for (int32 Number = 0; Number < Records; ++Number)
	{
		if (FindRecord(Number)->bHasVariants)
		{
			Varied.push_back(Number);
		}
	}
	REQUIRE(Varied.size() == 45);
	FOutcome Out;
	const std::vector<FClassicSoundSet> Sets = ClassicSets();
	for (std::size_t Index = 0; Index < Sets.size(); ++Index)
	{
		for (const int32 Given : {-1, 0, 63})
		{
			if (Index == 0)
			{
				for (int32 Number = 0; Number < Records; ++Number)
				{
					Out.U32(static_cast<uint32>(ClassicCue(*FindRecord(Number), Given, Sets[Index])));
				}
			}
			else
			{
				for (const int32 Number : Varied)
				{
					Out.U32(static_cast<uint32>(ClassicCue(*FindRecord(Number), Given, Sets[Index])));
				}
			}
		}
	}
	CHECK(Out.Digest() == SoundNumberDigests::Classic);
	CHECK(FindRecord(-1) == nullptr);
	CHECK(FindRecord(Records) == nullptr);
}

TEST_CASE("The Classic mode's alternatives and distance curve, and the easing, are each build's own", "[Sound]")
{
	CHECK(AlternativeDigest(Simulation::ELibraryRand::Shuffled) == SoundNumberDigests::Alternative[0]);
	CHECK(AlternativeDigest(Simulation::ELibraryRand::Wide) == SoundNumberDigests::Alternative[1]);
	CHECK(DistanceDigest(Simulation::EMultiplyAdd::Fused) == SoundNumberDigests::Distance[0]);
	CHECK(DistanceDigest(Simulation::EMultiplyAdd::Rounded) == SoundNumberDigests::Distance[1]);
	CHECK(EasedDigest(Simulation::EMultiplyAdd::Fused) == SoundNumberDigests::Eased[0]);
	CHECK(EasedDigest(Simulation::EMultiplyAdd::Rounded) == SoundNumberDigests::Eased[1]);
}

TEST_CASE("The Classic mode's music is asked for by its numbers, the scenes' own cue among them", "[Sound]")
{
	const auto Asked = [](int32 Number)
	{
		const FClassicMusic Found = ClassicMusicOf(Number);
		return std::array<int32, 2>{Found.Music, Found.Ambience};
	};
	CHECK(Asked(-1) == std::array<int32, 2>{0, 0});
	CHECK(Asked(0) == std::array<int32, 2>{0, 0});
	CHECK(Asked(2) == std::array<int32, 2>{2, 129});
	CHECK(Asked(11) == std::array<int32, 2>{14, 107});
	CHECK(Asked(0x6F)[0] == 414);
	CHECK(Asked(414) == std::array<int32, 2>{414, 0});
}
