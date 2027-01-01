#include "Support/StageLayers.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

namespace
{
	FItem Layer(std::string Label, int16 State, std::vector<FItem> Children, bool MemoryOff = false, int16 Group = 0)
	{
		return {EItemKind::Layer, std::move(Label), Group, FLayerFields{State,{},MemoryOff}, std::move(Children)};
	}

	FItem Rule(int32 Action, int32 Value, std::string Target = {}, std::string Text = {}, std::vector<FItem> Children = {})
	{
		FAIFields Fields;
		Fields.Trigger = 4;
		Fields.TriggerParam0 = 99;
		Fields.Action = Action;
		Fields.ActionParam0 = Value;
		Fields.ActionLabel = std::move(Target);
		Fields.ActionParamStr0 = std::move(Text);
		return {EItemKind::AI, {}, 0, std::move(Fields), std::move(Children)};
	}
}

TEST_CASE("Remembered stage rules restore once through nested actions and display groups", "[Simulation]")
{
	FSpriteFields Sprite;
	Sprite.Sprite.Anime = 3;
	FItem Pic{EItemKind::Sprite,"pic",0,Sprite,{}};
	auto Start = Layer("start",-1,{Rule(3,1)});
	auto End = Layer("end",-1,{Pic,Rule(2,5,"s@pic",{}, {Rule(1,2,"pic")}),
		Rule(5,0,"gate"),Rule(6,0,{},"belt-l"),Rule(4,1,"B")},false,2);
	auto A = Layer("A",0,{Start,End});
	auto B = Layer("B",0,{Layer("b0",-1,{}),Layer("b1",-1,{{EItemKind::Floor,{},0,FFloorFields{},{}}})},true);
	FItem Lane{EItemKind::Lane,{},0,FLaneFields{},{A,B,{EItemKind::Portal,"gate",0,FPortalFields{},{}},
		{EItemKind::StageCharacter,"box",0,FStageCharacterFields{},{}}}};
	FItemTree Tree{{},{EItemKind::StageTree,{},0,FStageTreeFields{},{{EItemKind::Stage,{},0,FStageFields{},{Lane}}}}};
	FMapStageFields Map;
	Map.StageDispFlag = 1;
	Map.StateFlags = {{"absent",20},{"A",2},{"s@A",3},{"A",65535},{"B",6},{"box",7},{"pic",8}};
	Tests::FOutcome Out;
	for (uint32 N = 0; N < 8; ++N)
	{
		FStageLayers Layers(Tree, &Map, N+1);
		FStageProgress Progress;
		const auto Key = [&](const char* Label) { return Layers.PersistedKey(Layers.Find(Label)); };
		if (N & 1) { Progress.Flags.set(3); }
		if (N & 4) { Progress.Flags.set(7); }
		if (N & 2) { Progress.RoundItems = {Key("A"),Key("box")}; }
		if (N == 5) { for (int32 I = 0; I < 64; ++I) { Progress.RoundItems[I] = I+1; } }
		if (N == 7) { Progress.RoundItems = {Key("A"),0,Key("box")}; }
		REQUIRE(Layers.Restore(Progress));
		Tests::RecordStageProgress(Out, Layers, Progress);
		Progress.Remember(Layers.Select(Layers.Find("A"), N%2 ? -1 : 1));
		REQUIRE(Layers.Restore(Progress));
		Tests::RecordStageProgress(Out, Layers, Progress);
	}
	CHECK(Out.Digest() == "0c20b4a943bcfbad");
}
