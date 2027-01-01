#include "Presentation/RoundStageMarker.h"
#include "Formats/Fmbs.h"
#include "Simulation/Sprites/Sprite.h"
#include "Simulation/StageLayers.h"
#include "Support/RefinedStageFiles.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using Simulation::EMultiplyAdd;

namespace
{
	void Record(Tests::FOutcome& Out, const FRoundStageMarker& Marker, FRoundStageItemRequests Requests)
	{
		auto Floats = [&](const auto& Values) { for (float V : Values) { Out.U32(std::bit_cast<uint32>(V)); } };
		for (const auto& Icon : Marker.Icons)
		{
			Out.U32(Icon.Animation);
			Floats(Icon.Position);
			Out.U32(std::bit_cast<uint32>(Icon.Rotation));
		}
		Floats(Marker.ItemPosition);
		Floats(Marker.RewardBounds);
		Floats(Marker.Bounds);
		Out.U8(Marker.HasRewards); Out.U8(Marker.Display); Out.U8(Marker.Current); Out.U8(Marker.ItemHidden);
		Out.U32((Requests.PreparedItem ? 3 : 0) + (Requests.OriginalItem ? 2 : 0) + int(Requests.DimOriginal));
		if (Requests.PreparedItem) { Out.U32(1); Out.U32(Requests.PreparedItem); Out.U32(Requests.Grade); }
		if (Requests.OriginalItem) { Out.U32(2); Out.U32(Requests.OriginalItem); }
		if (Requests.DimOriginal) { Out.U32(3); }
	}
}

TEST_CASE("Round stage markers refresh their ten icons, reward sprites and bounds", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	const auto Rule = GENERATE(EMultiplyAdd::Rounded,EMultiplyAdd::Fused);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	Tests::FOutcome Corpus;
	int Count = 0;
	for (const auto& Path : Tests::EnglishRefinedFiles(Found,".orb"))
	{
		const auto Data = Files->Read(Path);
		REQUIRE(Data);
		const auto Tree = ReadItemTree(*Data,ReleasePlatform(Release));
		REQUIRE(Tree);
		const auto& Stages = Tree->Root.Children.at(0).Children;
		Tests::FOutcome Out;
		int Battle = 0;
		for (std::size_t I = 0; I < Stages.size(); ++I)
		{
			FRoundRewardMap Entry;
			Entry.Map = std::get<FMapStageFields>(Stages[I].Fields);
			Entry.Location.BattleIndex = Entry.Map.LoopStage || Entry.Map.StageBattle == 2 ? Battle++ : -1;
			FRoundStageMarker Marker;
			for (int N = 0; N < 4; ++N)
			{
				FStageProgress Progress;
				for (auto Flag : Entry.Map.OedDrops)
				{
					if (N == 3 || (N == 2 && Flag%2 == 0)) { Progress.Flags.set(Flag); }
				}
				Entry.Treasure.OriginalFirstItem = N >= 2 ? Entry.Map.Treasures[0].TrItemID : 0;
				Entry.Treasure.FirstExchanged = N == 3;
				const int Grade = static_cast<int>((I+N)%6)-1;
				FStageGrades Grades;
				Grades.Improve(0,1,Entry.Location.BattleIndex,Grade);
				const FRoundStageIconContext Context{Progress,Grades,0,1,N==3 ? ~0u : 0u,OriginalRoundMaskShift(Release),Rule};
				auto Requests = Marker.Refresh(Entry,Context,{N!=0,N==1 || N==2},N==1);
				Record(Out,Marker,Requests);
				++Count;
			}
		}
		for (char C : Out.Digest()) { Corpus.U8(C); }
	}
	CHECK(Count == 3868);
	CHECK(Corpus.Digest() == (Rule == EMultiplyAdd::Rounded ? "33a4b4b247aff01f" : "b35459a3ebeb3ccf"));
}

TEST_CASE("Round-map reward items change the shared item sprite and expose its grade track", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("OnMemory/REHD_OnMemory.mbs");
	REQUIRE(Data);
	const auto Set = ReadFmbs(*Data);
	REQUIRE(Set);
	Simulation::FSprite Sprite;
	Sprite.Set = &*Set;
	Sprite.Flags = Simulation::SpriteFlags::Playing;
	FRoundRewardMap Entry;
	Entry.Map.StageBoxMin = {0,-40};
	Entry.Map.StageBoxMax = {5000,360};
	Entry.Map.Pos = {117.25f,-34.5f};
	Entry.Map.LoopStage = true;
	Entry.Location.BattleIndex = 0;
	FRoundStageMarker Marker;
	FStageProgress Progress;
	FStageGrades Grades;
	Tests::FOutcome Out;
	constexpr std::array Items{1,244,375,375,376,400,401,404,413,250,371,503,532,845,846,-1,0};
	for (std::size_t I = 0; I < Items.size(); ++I)
	{
		for (int N = 0; N < 3; ++N)
		{
			Entry.Map.Treasures[0].TrItemID = Items[I];
			Entry.Map.Treasures[0].TrItemGrade = static_cast<uint16>((I+N)%12);
			Entry.Treasure.OriginalFirstItem = N == 1 ? Items[I] : N == 2 ? 375 : 0;
			Entry.Treasure.FirstExchanged = N == 2;
			const FRoundStageIconContext Context{Progress,Grades,0,12,N==2 ? 1u : 0u,OriginalRoundMaskShift(Release),
				EMultiplyAdd::Rounded};
			Marker.Refresh(Entry,Context,{true,true},false,&Sprite);
			Out.U16(Sprite.Animation);
			Out.U32(std::bit_cast<uint32>(Sprite.Matrix.Rows[3][0]));
			Out.U32(std::bit_cast<uint32>(Sprite.Matrix.Rows[3][1]));
			Out.U8((Sprite.Flags & Simulation::SpriteFlags::Hidden) != 0);
			const auto C = Sprite.Colours[0];
			for (uint8 V : {C.R,C.G,C.B,C.A}) { Out.U8(V); }
			Out.U16(static_cast<uint16>(Sprite.Tracks.size()));
			for (const auto& Track : Sprite.Tracks) { Out.U8((Track.Flags & Simulation::SpriteTrackFlags::Hidden) != 0); }
		}
	}
	CHECK(Out.Digest() == "0bccb66acae6ef78");
}
