#include "Formats/ItemTree.h"
#include "Formats/RefinedParameters.h"
#include "Formats/RefinedTables.h"
#include "Games/GameFiles.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Random/MersenneTwister.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

using namespace Psypher;

TEST_CASE("A fallen enemy's loot rolls each table and takes the second game's items", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	auto Read = [&](std::string_view Path) {
		auto Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		return std::move(*Bytes);
	};
	const auto Platform = ReleasePlatform(Release);
	const auto Second = ReadSecondGameItems(Read("Other/SecondGameItem.bin"),Platform);
	const auto Params = ReadRefinedParameters(Read("DbReg/DbReg.drg"),Platform);
	REQUIRE(Second);
	REQUIRE(Params);
	FEncounterAcquisitions Acquired;
	Acquired.Counts[35] = 1;
	Simulation::FMersenneTwister Random;
	Tests::FOutcome Outcome;
	for (int Profile = 0; Profile < 6; ++Profile)
	{
		for (int Table = -1; Table <= 175; ++Table)
		{
			const int N = Profile * 177 + Table + 1;
			FActorDrops Drops;
			Drops.Table = Table;
			Drops.RoundClearBoss = N % 4 == 0;
			Drops.SkipUpgrade = Profile == 5;
			Drops.SkipTableRoll = Profile == 5 && N % 2 == 0;
			if (N % 3) { Drops.Items.push_back({375, 2, 3}); }
			// Nothing is rolled while a scene plays, and the first profile has no player to better the odds.
			if (Profile != 5 || N % 3 != 0)
			{
				Drops.PrepareRelease(Random, std::array{1.0f, 1.5f, 0.0f, 2.0f, 0.5f, 1.0f}[Profile],
					std::array{1.0f, 1.0f, 1.0f, 1.25f, 1.75f, 0.75f}[Profile], Profile >= 3, *Params, *Second, Acquired);
			}
			const bool bPlaying = Profile != 5 || N % 3 != 0;
			Outcome.U8(static_cast<uint8>(Drops.Items.size()));
			// A bag holds them, save for a round's boss, whose items scatter.
			Outcome.U8(bPlaying && !Drops.RoundClearBoss && !Drops.Items.empty() && N % 13 != 0);
			for (const auto& Row : Drops.Items)
			{
				Outcome.U32(Row.Item); Outcome.U32(Row.Grade); Outcome.U32(Row.Count);
			}
			Outcome.U32(Random.Next());
		}
	}
	CHECK(Outcome.Digest() == "9e812e00ed369977");

	// Cornelius's first Endelphia arrangement uses one 100-percent row.
	const auto Arrangement = ReadItemTree(Read("EnemyArrange/COR/1_Endelphia_ARRANGE00.oeb"),Platform);
	REQUIRE(Arrangement);
	const FCharacterFields* Treasure = nullptr;
	auto FindTreasure = [&](auto&& Self,const FItem& Node) -> void {
		if (const auto* C = std::get_if<FCharacterFields>(&Node.Fields); C && C->DropTableIndex == 123) { Treasure = C; }
		for (const auto& Child : Node.Children) { Self(Self,Child); }
	};
	FindTreasure(FindTreasure,Arrangement->Root);
	REQUIRE(Treasure);
	// The draw's top misses it in the original (C6); the port's fix pays it, and either way takes the same draw.
	for (const EGuaranteedDrops Guaranteed : {EGuaranteedDrops::AlwaysPay, EGuaranteedDrops::OriginalOdds})
	{
		for (uint32 LowWord : {32766u,32767u})
		{
			Simulation::FMersenneTwister Trial;
			while (true)
			{
				auto Next = Trial;
				if ((Next.Next() & 32767u) == LowWord) { break; }
				Trial = Next;
			}
			auto After = Trial;
			After.Next();
			FActorDrops Drops;
			Drops.Assign(*Treasure,false,{});
			Drops.PrepareRelease(Trial,1,1,false,*Params,*Second,Acquired,Guaranteed);
			CHECK(Trial == After);
			if (LowWord == 32767 && Guaranteed == EGuaranteedDrops::OriginalOdds) { CHECK(Drops.Items.empty()); }
			else
			{
				REQUIRE(Drops.Items.size() == 1);
				CHECK(Drops.Items[0].Item == 393);
				CHECK(Drops.Items[0].Count == 3);
			}
		}
	}
}
