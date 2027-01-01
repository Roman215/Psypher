#include "Games/GameFiles.h"
#include "Simulation/EncounterScore.h"
#include "Simulation/ArrangementEncounter.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/RefinedStageFiles.h"

using namespace Psypher;

TEST_CASE("All authored encounter time allowances follow either Belial rule on either release", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto P = ReadRefinedParameters(*Data,ReleasePlatform(Release));
	REQUIRE(P);
	std::array<Tests::FOutcome,2> Out;
	const auto Paths = Tests::EnglishRefinedFiles(Found,".oeb");
	REQUIRE(Paths.size() == 1033);
	FStageProgress Progress;
	FArrangementPreparation Prep;
	Prep.Round = 5;
	Prep.Progress = 5;
	Prep.Type16Enabled = true;
	for (const auto& Path : Paths)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		const auto Tree = ReadItemTree(*File,ReleasePlatform(Release));
		REQUIRE(Tree);
		for (int I = 0; I < 2; ++I)
		{
			const auto Rule = I == 0 ? EBelialScoreTime::NinetySeconds : EBelialScoreTime::TwoMinutes;
			Out[I].U32(FArrangementEncounter::Prepare(*Tree,Prep,Progress,*P,Rule).ScoreTimeLimit);
			if (!Path.ends_with("BossRush_ARRANGE08.oeb")) { continue; }
			for (uint8 D = 0; D < 4; ++D)
			{
				const uint32 Limit = I == 0 ? (D<2 ? 12600 : 18900) : (D<2 ? 14400 : 21600);
				for (bool Extended : {false,true})
				{
					CHECK(FArrangementEncounter::Prepare(*Tree,Prep,Progress,*P,Rule,D,Extended).ScoreTimeLimit ==
						Limit+(Extended ? 36000 : 0));
				}
			}
		}
	}
	CHECK(Out[0].Digest() == "3d8fa33c07caf81a");
	CHECK(Out[1].Digest() == "2414714bf5e7f02a");
}

TEST_CASE("Encounter performance samples health, recent damage dealt, damage taken and elapsed time", "[Simulation]")
{
	FRefinedParameters P;
	P.Values.resize(P.Count);
	P.Values[6634] = 30;
	P.Values[6635] = 20;
	P.Values[6636] = 150;
	for (auto Arithmetic : {Simulation::EMultiplyAdd::Rounded,Simulation::EMultiplyAdd::Fused})
	{
		FEncounterScore Score;
		Tests::FOutcome Outcome;
		float X = 0, Y = 0;
		for (int N = 0; N < 768; ++N)
		{
			if (N%128 == 0) { Score = {}; Score.Tallies[18] = 0.035f; }
			if (N%7)
			{
				X = static_cast<float>(37*N);
				Y = -0.5f*N;
				Score.Sample({(N%11)/10.f,(N*11%151)/57.f,N*7%31,Arithmetic},N%128,N/128*7,P);
			}
			Outcome.U32(Simulation::FloatBits(X));
			Outcome.U32(Simulation::FloatBits(Y));
			for (int I : {6,14,16,17,18}) { Outcome.U32(Simulation::FloatBits(Score.Tallies[I])); }
		}
		CHECK(Outcome.Digest() == (Arithmetic == Simulation::EMultiplyAdd::Rounded ? "c198cbc028df7b99" : "34972c4ecd0f227c"));
	}
}

TEST_CASE("Stage clear grades the battle and appends its two reward lists", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("Other/ScoreParam.bin");
	REQUIRE(Data);
	const auto Table = ReadScoreTable(*Data,ReleasePlatform(Release));
	REQUIRE(Table);
	Tests::FOutcome Outcome;
	for (int N = 0; N < 384; ++N)
	{
		FMapStageFields Map;
		Map.Difficulty = N%7-1;
		for (int K = 0; K < 3; ++K)
		{
			Map.Treasures[K] = {0,std::array{0,10,244,382,401,404,643,724,0}[(N+K*2)%9],
				static_cast<uint16>(1+K+N%4),static_cast<uint16>(2*K+N%7)};
		}
		FEncounterScore Score;
		for (int I = 0; I < 24; ++I) { Score.Tallies[I] = static_cast<float>(N*(I+1)%97-8)*0.3125f; }
		Score.Rewards = Score.Treasures = {{3,0,1}};
		for (int Repeat = 0; Repeat < 2; ++Repeat)
		{
			Score.Tally({&*Table,N%13 ? &Map : nullptr,static_cast<uint32>(N%8),N%19==0 ? 5 : 0},200+N);
			for (auto V : Score.RewardCounts) { Outcome.U32(V); }
			for (auto V : {Score.Grade,Score.Score,Score.StageTicks}) { Outcome.U32(V); }
			for (auto Part : Score.Parts) { Outcome.U32(Simulation::FloatBits(Part)); }
			for (auto List : {&Score.Rewards,&Score.Treasures})
			{
				Outcome.U32(static_cast<uint32>(List->size()));
				for (auto Drop : *List) { Outcome.U32(Drop.Item); Outcome.U32(Drop.Grade); Outcome.U32(Drop.Count); }
			}
		}
	}
	CHECK(Outcome.Digest() == "d1246e4c322e83fd");
}
