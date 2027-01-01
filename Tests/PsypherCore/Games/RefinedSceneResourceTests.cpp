#include "Formats/ItemTree.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSceneResource.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

using namespace Psypher;

TEST_CASE("Map stages bind three round resources within their path buffers", "[Scene][Games]")
{
	FItemTree Tree;
	Tree.Resources = {"Stage/Area.osb","EnemyArrange/a.oeb","msgsheet/DramaMsg_X.fms","",
		std::string(259,'s'),std::string(260,'a'),std::string(300,'z')};
	Tests::FOutcome Out;
	for (uint16 I = 0; I < 9; ++I)
	{
		FMapStageFields Fields;
		Fields.OsbResID = I;
		Fields.OebResID = (I+1)%9;
		Fields.DramaFmsResID = I == 8 ? 65535 : (I+2)%9;
		const auto Bound = MapStageResources(Tree, Fields);
		for (auto Path : {Bound.Stage, Bound.EnemyArrangement, Bound.DialogueSheet})
		{
			for (char C : Path) { Out.U8(C); }
			Out.U8(0);
		}
	}
	CHECK(Out.Digest() == "fe1c687fe4181a56");
}

TEST_CASE("A stage character opens its authored scene and voice variant", "[Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Bytes = Files->Read("EnemyArrange/COR/1_Endelphia_HOME01.oeb");
	REQUIRE(Bytes);
	const auto Tree = ReadItemTree(*Bytes, ReleasePlatform(Release));
	REQUIRE(Tree);
	Tests::FOutcome Paths;
	std::vector<std::string_view> Names;
	const auto Visit = [&](auto&& Self, const FItem& Item) -> void {
		if (const auto* Character = std::get_if<FCharacterFields>(&Item.Fields))
		{
			Names.push_back(CharacterScenePath(*Tree, *Character));
		}
		for (const auto& Child : Item.Children) { Self(Self, Child); }
	};
	Visit(Visit, Tree->Root);
	REQUIRE(Names.size() == 7);
	FCharacterFields Past;
	Past.OdbResID = static_cast<uint16>(Tree->Resources.size());
	Names.push_back(CharacterScenePath(*Tree, Past));
	for (const auto& Name : Names)
	{
		for (const char C : Name) { Paths.U8(C); }
		Paths.U8(0);
	}
	CHECK(Paths.Digest() == "658423be41b74963");
	const std::array<std::string_view, 2> Cases{Names.front(), "EventTxt/TEST1.ODB"};
	for (const auto& Path : Cases)
	{
		Tests::FOutcome Out;
		for (const bool English : {false, true})
		{
			const auto Scene = LoadRefinedScene(*Files, Path, English);
			REQUIRE(Scene);
			Out.U8(Scene->HasPlayerTrack);
			for (const char C : Scene->Path) { Out.U8(C); }
			Out.U8(0);
			for (const auto Source : {EScenePageSource::Resource, EScenePageSource::SuppliedScript})
			{
				struct FRequest { bool Switch; int32 Phase, Page; };
				constexpr FRequest Requests[] = {{false,0,-1}, {true,1,-1}, {true,0,-1},
					{true,0,0}, {false,0,1}, {false,0,2}};
				for (const auto& R : Requests)
				{
					const auto* Page = SelectRefinedScenePage(Scene->Script, Source, R.Page, R.Switch, R.Phase);
					Out.U16(Page ? Page->Length : 0xffff);
				}
			}
		}
		CHECK(Out.Digest() == (Path == Names.front() ? "3823dd105cb6538f" : "e719f2d5c210da3c"));
	}
}
