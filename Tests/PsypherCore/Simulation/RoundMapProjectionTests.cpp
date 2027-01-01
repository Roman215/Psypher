#include "Presentation/RoundMapProjection.h"
#include "Support/RefinedStageFiles.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using Simulation::EMultiplyAdd;

namespace
{
	void RecordLayout(Tests::FOutcome& Out, const FRoundMapProjection& Layout)
	{
		Out.U32(Layout.Icon);
		Out.U32(Layout.AlternateIcon);
		for (float V : {Layout.Radius,Layout.Size[0],Layout.Size[1]}) { Out.U32(std::bit_cast<uint32>(V)); }
		Out.U32(Layout.SizeClass);
		for (float V : Layout.Bounds) { Out.U32(std::bit_cast<uint32>(V)); }
	}

	void RecordPortal(Tests::FOutcome& Out, const FRoundMapProjection& Layout, const FMapPortalFields& Portal)
	{
		const auto Placement = Layout.PlacePortal(Portal,{});
		for (float V : Placement.Marker.Position) { Out.U32(std::bit_cast<uint32>(V)); }
		for (float V : Placement.Direction) { Out.U32(std::bit_cast<uint32>(V)); }
	}
}

TEST_CASE("Round maps project every stage and portal from the game's files", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	const auto Rule = GENERATE(EMultiplyAdd::Rounded,EMultiplyAdd::Fused);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	Tests::FOutcome Out;
	int Maps = 0, Portals = 0;
	const auto Visit = [&](auto&& Self, const FItem& Item) -> void
	{
		if (const auto* Stage = std::get_if<FMapStageFields>(&Item.Fields))
		{
			const FRoundMapProjection Layout(*Stage,Rule);
			RecordLayout(Out,Layout);
			++Maps;
			for (const auto& Child : Item.Children)
			{
				RecordPortal(Out,Layout,std::get<FMapPortalFields>(Child.Fields));
				++Portals;
			}
		}
		else { for (const auto& Child : Item.Children) { Self(Self,Child); } }
	};
	for (const auto& Path : Tests::EnglishRefinedFiles(Found,".orb"))
	{
		const auto Data = Files->Read(Path);
		REQUIRE(Data);
		const auto Tree = ReadItemTree(*Data,ReleasePlatform(Release));
		REQUIRE(Tree);
		Visit(Visit,Tree->Root);
	}
	CHECK(Maps == 967);
	CHECK(Portals == 2498);
	CHECK(Out.Digest() == (Rule == EMultiplyAdd::Fused ? "60d9d2519f08f9f4" : "18a4dc4cdaee0eb9"));
}

TEST_CASE("Round map projections handle empty bounds, size thresholds and repeated turns", "[Presentation]")
{
	const auto Rule = GENERATE(EMultiplyAdd::Rounded,EMultiplyAdd::Fused);
	Tests::FOutcome Out;
	for (int I = 0; I < 512; ++I)
	{
		FMapStageFields Stage;
		Stage.StageBoxMin = {12.25f,-180.f};
		const float Width = std::array{0.f,1999.75f,2000.f,3999.75f,4000.f,5999.75f,6000.f,7999.75f,8000.f}[I%9];
		Stage.StageBoxMax = {12.25f + Width,-180.f + std::array{0.f,1999.75f,2000.f}[I%3]};
		if (I%23 == 0) { Stage.StageBoxMin = {100000,100000}; Stage.StageBoxMax = {-100000,-100000}; }
		Stage.Pos = {31.75f,-60.25f};
		Stage.LoopStage = I%2 != 0;
		Stage.StageBattle = I%5 == 0 ? 2 : 0;
		Stage.Rotate = I * 17.125f;
		const FRoundMapProjection Layout(Stage,Rule);
		RecordLayout(Out,Layout);
		FMapPortalFields Portal;
		Portal.WorldPos = {I * 379.8125f - 28000.f,87.125f};
		RecordPortal(Out,Layout,Portal);
		Portal.WorldPos = {-I * 73.3125f,-65.f};
		RecordPortal(Out,Layout,Portal);
	}
	CHECK(Out.Digest() == (Rule == EMultiplyAdd::Fused ? "94a1ae8272c9befb" : "9f1b43091c742fb1"));
}
