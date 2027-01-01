#include "Games/GameFiles.h"
#include "Simulation/MapTreasure.h"
#include "Simulation/RoundMemory.h"
#include "Support/Outcome.h"
#include "Support/RefinedStageFiles.h"

using namespace Psypher;

TEST_CASE("Round binding prepares ordered map rewards with persistent battle grades", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	auto Read = [&](std::string_view Path) { auto Data = Files->Read(Path); REQUIRE(Data); return std::move(*Data); };
	const auto Platform = ReleasePlatform(Release);
	const auto Exchange = ReadExchangeTable(Read("Other/ExchangeItem.bin"),Platform);
	const auto Second = ReadSecondGameItems(Read("Other/SecondGameItem.bin"),Platform);
	const auto Params = ReadRefinedParameters(Read("DbReg/DbReg.drg"),Platform);
	REQUIRE(Exchange);
	REQUIRE(Second);
	REQUIRE(Params);
	Simulation::FMersenneTwister Random;
	Tests::FOutcome Out;
	int Count = 0;
	for (const auto& Path : Tests::EnglishRefinedFiles(Found,".orb"))
	{
		const auto Tree = ReadItemTree(Read(Path),Platform);
		REQUIRE(Tree);
		for (int Visit = 0; Visit < 2; ++Visit)
		{
			FStageGrades Grades;
			if (Visit) { for (std::size_t I = 0; I < Grades.Bytes.size(); ++I) { Grades.Bytes[I] = static_cast<uint8>(I%6); } }
			auto Maps = PrepareRoundRewardMaps(*Tree,1,Grades,{*Exchange,*Params,*Second,nullptr,3,Visit ? 10 : 5,-1,Visit!=0},Random);
			REQUIRE(Maps);
			for (const auto& Entry : *Maps)
			{
				Out.U32(Entry.Location.BattleIndex);
				Out.U16(Entry.Location.MapOrdinal);
				Out.U16(Entry.Map.OedDrops.empty() ? 0 : Entry.Map.OedDrops.front());
				for (int I = 0; I < 3; ++I)
				{
					const auto& T = Entry.Map.Treasures[I];
					Out.U32(T.TrRank); Out.U32(T.TrItemID); Out.U16(T.TrItemNum); Out.U16(T.TrItemGrade);
				}
				++Count;
			}
			Out.U32(Random.Next());
		}
	}
	CHECK(Count == 1934);
	CHECK(Out.Digest() == "9ffd9095463642a7");
}

TEST_CASE("A round remembers the battles won and the best grade of each", "[Simulation]")
{
	for (const ERoundMaskShift Shift : {ERoundMaskShift::LowFiveBits, ERoundMaskShift::LowSixBits})
	{
		FRoundMemory Memory;
		Memory.Shift = Shift;
		Tests::FOutcome Out;
		for (int32 N = 0; N < 3120; ++N)
		{
			const int32 Round = std::array{1, 2, 8, 9, 10, 11, 0, 12}[N / 5 % 8];
			const int32 Battle = N / 17 % 32;
			const int32 Grade = std::array{4, 2, 0, 3, 1, 5}[N / 3 % 6];
			const bool bBoss = Round == 10 ? N % 7 == 0 : N % 11 == 0, bKnown = N % 13 != 0;
			if (N % 57 == 0)
			{
				Memory.Begin();
			}
			if (bKnown)
			{
				// The eleventh counts its stages where the others count their battles.
				Memory.Win(N % 5, Round, Round == 11 ? 63 - Battle : Battle, bBoss ? std::nullopt : std::optional(N % 3 ? Grade : (Grade + 2) % 5));
			}
			// With what the original's own routine leaves beside them.
			Out.U32(2 | 16);
			Out.U32(bKnown && N % 2 != 0 ? 1 << 20 : 0);
			Out.U32(Memory.WonBattles());
			Out.U8(bKnown && !bBoss);
			if (N % 31 == 0)
			{
				for (const uint8 Byte : Memory.Grades.Bytes)
				{
					Out.U8(Byte);
				}
			}
		}
		for (const uint8 Byte : Memory.Grades.Bytes)
		{
			Out.U8(Byte);
		}
		CHECK(Out.Digest() == (Shift == ERoundMaskShift::LowFiveBits ? "9dadd74c5230abc9" : "cc26cfdfcc2d1b46"));
	}
}
