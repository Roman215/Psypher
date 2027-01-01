#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Games/SceneryResources.h"
#include "Presentation/StageScenery.h"
#include "Simulation/StageGeometry.h"
#include "Simulation/StageLayers.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/RefinedStageFiles.h"

#include <algorithm>
#include <bit>
#include <map>
#include <set>

using namespace Psypher;

TEST_CASE("Interaction rules locate each authored door on its floor and select the first rule in reach", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Paths = Tests::EnglishRefinedFiles(Found, ".osb");
	Tests::FOutcome Out;
	int32 Count = 0;
	std::map<std::string, FSpriteAnimationSet> Art;
	for (const auto& Path : Paths)
	{
		CAPTURE(Path);
		auto Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		auto Tree = ReadItemTree(*Bytes, ReleasePlatform(Release));
		REQUIRE(Tree);
		std::vector<int32> Rules;
		int32 ItemIndex = 1;
		const auto Visit = [&](auto&& Self, const FItem& Parent) -> void {
			for (const auto& Child : Parent.Children)
			{
				++ItemIndex;
				if (const auto* AI = std::get_if<FAIFields>(&Child.Fields); AI && (AI->Trigger == 7 || AI->Trigger == 8))
				{
					Rules.push_back(ItemIndex);
				}
				Self(Self, Child);
			}
		};
		Visit(Visit, Tree->Root);
		if (Rules.empty()) { continue; }
		Count += static_cast<int32>(Rules.size());
		FStageLayers Layers(*Tree);
		auto Layout = BuildStageGeometry(Layers);
		REQUIRE(Layout);
		const auto Sprites = Presentation::StageSceneryItems(*Tree);
		Layers.RefreshInteractionPoints(*Layout, [&](int32 Index) -> FStageRuleBounds {
			const auto S = std::find_if(Sprites.begin(), Sprites.end(), [&](const auto& Item) { return Item.ItemIndex == Index; });
			REQUIRE(S != Sprites.end());
			auto Name = SceneryResources(*Tree, S->Fields.Sprite).Animation;
			auto [It, New] = Art.try_emplace(Name);
			if (New)
			{
				auto File = Files->Read(Name);
				REQUIRE(File);
				auto Set = ReadFmbs(*File);
				REQUIRE(Set);
				It->second = std::move(*Set);
			}
			Presentation::FStageScenerySprite Scenery;
			REQUIRE(Scenery.Bind(*S, It->second, Layers));
			return {Scenery.Bounds, S->View};
		});
		for (int32 I : Rules)
		{
			Out.U32(I);
			for (float V : Layers.Item(I)->InteractionPoint) { Out.U32(std::bit_cast<uint32>(V)); }
		}
		for (int32 I : Rules)
		{
			const auto [X,Y] = Layers.Item(I)->InteractionPoint;
			const float W = Layout->StageWidth;
			for (auto Offset : {std::array{0.f,0.f}, {-150.f,-150.f}, {150.f,100.f}, {150.125f,0.f},
				{0.f,-150.125f}, {0.f,100.125f}, {W,0.f}, {-W,0.f}})
			{
				const std::array Point{X+Offset[0], Y+Offset[1]};
				const int32 Key = Layers.InteractionRule(Point, 7, *Layout);
				const int32 Ordinary = Layers.InteractionRule(Point, 8, *Layout);
				Out.U32(Key);
				Out.U32(Ordinary);
				CHECK(Layers.PlayerInteractionRule(Point, *Layout) == (Key ? Key : Ordinary));
			}
		}
	}
	CHECK(Count == 67);
	CHECK(Out.Digest() == "fb16bc6c3043aaee");
}
