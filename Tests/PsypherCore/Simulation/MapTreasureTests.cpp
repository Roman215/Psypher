#include "Simulation/MapTreasure.h"
#include "Support/RefinedStageFiles.h"

using namespace Psypher;

TEST_CASE("Map treasures upgrade, exchange and consume the original sequence of random draws", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	const auto Platform = ReleasePlatform(Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	auto Read = [&](std::string_view Path) {
		auto Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		return std::move(*Bytes);
	};
	const auto Exchange = ReadExchangeTable(Read("Other/ExchangeItem.bin"),Platform);
	const auto Second = ReadSecondGameItems(Read("Other/SecondGameItem.bin"),Platform);
	const auto Params = ReadRefinedParameters(Read("DbReg/DbReg.drg"),Platform);
	REQUIRE(Exchange);
	REQUIRE(Second);
	REQUIRE(Params);
	Simulation::FMersenneTwister Random;
	auto Sample = [&](Tests::FOutcome& Outcome, FMapStageFields Map, int N, int Profile) {
		FEncounterAcquisitions Owned;
		const bool Have = Profile == 2;
		Owned.PlayerFlags = Have ? 15 : 0;
		Owned.Indexed.fill(Have);
		Owned.BeforeIndexed = Have;
		Owned.Counts.fill(Have);
		FMapTreasureState State;
		State.SlotFlags = {1,2,3};
		FMapTreasureRules Rules{*Exchange,*Params,*Second,&Owned,N%10-1,N%3 ? 5 : 10,Profile == 1 ? 3 : -1,Profile >= 2};
		REQUIRE_FALSE(State.Prepare(Map,Rules,Random));
		Outcome.U16(Map.OedDrops.empty() ? 0 : Map.OedDrops.front());
		Outcome.U32(State.OriginalFirstItem);
		Outcome.U8(State.FirstExchanged);
		for (int I = 0; I < 3; ++I)
		{
			const auto& T = Map.Treasures[I];
			Outcome.U32(T.TrRank);
			Outcome.U32(T.TrItemID);
			Outcome.U16(T.TrItemNum);
			Outcome.U16(T.TrItemGrade);
			Outcome.U8(State.SlotFlags[I]);
		}
	};
	Tests::FOutcome Controls, Authored;
	constexpr std::array Items{0,3,202,244,250,371,375,400,401,419,567,650,704,831,840};
	for (int N = 0; N < 1024; ++N)
	{
		FMapStageFields Map;
		Map.LoopStage = N%7 != 0;
		Map.OedDrops.resize(N%3,2);
		for (int I = 0; I < 3; ++I)
		{
			Map.Treasures[I] = {I-1,Items[(N/(I+1)+I*5)%Items.size()],static_cast<uint16>(I+1),
				static_cast<uint16>(N%13==0 ? 65535 : N%10)};
		}
		Sample(Controls,Map,N,N%4);
	}
	Controls.U32(Random.Next());
	CHECK(Controls.Digest() == "c7de4acbf57e87cb");
	int N = 0;
	for (const auto& Path : Tests::EnglishRefinedFiles(Found,".orb"))
	{
		const auto Tree = ReadItemTree(Read(Path),Platform);
		REQUIRE(Tree);
		auto Visit = [&](auto&& Self, const FItem& Item) -> void {
			if (const auto* M = std::get_if<FMapStageFields>(&Item.Fields))
			{
				for (int Profile = 0; Profile < 4; ++Profile) { Sample(Authored,*M,N,Profile); }
				++N;
			}
			for (const auto& Child : Item.Children) { Self(Self,Child); }
		};
		Visit(Visit,Tree->Root);
	}
	CHECK(N == 967);
	Authored.U32(Random.Next());
	CHECK(Authored.Digest() == "98968dd3cb93ce1f");
}
