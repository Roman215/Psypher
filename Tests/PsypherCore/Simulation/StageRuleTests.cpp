#include "Games/GameFiles.h"
#include "Simulation/StageRuleInputs.h"
#include "Simulation/StageGeometry.h"
#include "Presentation/StageActorPass.h"
#include "Simulation/Sprites/Sprite.h"
#include "Support/GameFiles.h"
#include "Support/StageLayers.h"
#include "Support/RefinedStageFiles.h"

#include <set>

using namespace Psypher;

namespace
{
	void PlayRules(Tests::FOutcome& Out, const FItemTree& Tree, uint32& Total)
	{
		std::vector<int32> Sprites, Rules, Interactions;
		int32 Index = 1, Ticks = 18;
		const auto Visit = [&](auto&& Self, const FItem& Parent) -> void {
			for (const auto& Item : Parent.Children)
			{
				++Index;
				if (Item.Kind == EItemKind::Sprite) { Sprites.push_back(Index); }
				if (const auto* Rule = std::get_if<FAIFields>(&Item.Fields))
				{
					Rules.push_back(Index);
					if (Rule->Trigger == 4) { Ticks = 285; }
					if (Rule->Trigger == 7 || Rule->Trigger == 8) { Interactions.push_back(Index); }
				}
				Self(Self, Item);
			}
		};
		Visit(Visit, Tree.Root);
		if (Rules.empty()) { return; }
		Total += static_cast<uint32>(Rules.size());
		FStageLayers Layers(Tree);
		FStageProgress Progress;
		FSpriteAnimationSet Animations;
		Animations.Animations.resize(1);
		std::array<Simulation::FSprite, 8> Poses;
		for (size_t Phase = 0; Phase < Poses.size(); ++Phase)
		{
			auto& Sprite = Poses[Phase];
			Sprite.Set = &Animations;
			Sprite.Animation = 0;
			Sprite.Flags = Phase <= 1 ? Simulation::SpriteFlags::Marked : 0;
			Sprite.Tracks.resize(1);
			Sprite.Tracks[0].Flags = Phase == 5 ? Simulation::SpriteTrackFlags::Turned : 0;
		}
		FStageRuleInputs Inputs;
		for (int32 Tick = 0; Tick < Ticks; ++Tick)
		{
			const auto Equipment = std::array{353,354,359,360,-1}[Tick/2%5];
			Inputs.Equipment[1] = Equipment == -1 ? std::nullopt : std::optional(Equipment);
			Inputs.Equipment[2] = Tick%9 == 2 ? std::optional(356) : std::nullopt;
			Inputs.PlayerFlag6 = Tick/3%2 != 0;
			Inputs.ReadTarget = [&](int32 I) {
				const int32 P = (Tick+I)%8;
				FStageRuleTarget Target;
				Target.CameraEventEntered = P == 3;
				Target.FloorOccupied = P < 3;
				Target.SpriteDirty = P == 1;
				Target.Sprite = &Poses[P];
				Target.PortalLinked = P != 2 && P < 4;
				Target.CharacterPresent = P != 6;
				Target.CharacterLife = P == 4 ? 0 : 1;
				Target.CharacterAction = P == 3 ? 100 : 7;
				return Target;
			};
			for (int32 I : Sprites) { Layers.SceneryPrepared(I); }
			for (int32 I : Interactions) { if ((Tick+I)%8 == 5) { Layers.RequestInteraction(I); } }
			Layers.StepRules(Inputs, Progress);
			Layers.AdvanceRuleTimers();
			for (int32 I : Rules)
			{
				const auto& State = *Layers.Item(I);
				Out.U32(State.RuleStep);
				Out.U32(State.RuleTicks);
				Out.U8(State.InteractionRequested);
			}
		}
		Tests::RecordStageProgress(Out, Layers, Progress);
	}
}

TEST_CASE("Linked stage rules combine sibling conditions before applying their actions in reverse order", "[Simulation]")
{
	FSpriteFields Picture;
	Picture.Sprite.Anime = 2;
	FItem Lane{EItemKind::Lane,{},0,FLaneFields{},{{EItemKind::Sprite,"picture",0,Picture,{}}}};
	for (int32 Length : {3,6,14})
	{
		for (int32 J = 0; J < Length; ++J)
		{
			FAIFields Rule;
			Rule.Trigger = J%3 ? 10 : 9;
			Rule.TriggerParam0 = J%3 ? J%2 : 354;
			Rule.TriggerParam1 = J%2;
			Rule.ActionLabel = "picture";
			Rule.Action = J%4 == 2 ? 2 : 1;
			Rule.ActionParam0 = J+1;
			Rule.AndOr = static_cast<uint8>(J == 0 ? 0 : Length == 14 ? 1 : 1+J%2);
			Lane.Children.push_back({EItemKind::AI,{},0,std::move(Rule),{}});
		}
		Lane.Children.push_back({EItemKind::Floor,{},0,FFloorFields{},{}});
	}
	FItemTree Tree{{},{EItemKind::StageTree,{},0,FStageTreeFields{},{{EItemKind::Stage,{},0,FStageFields{},{Lane}}}}};
	uint32 Total = 0;
	Tests::FOutcome Out;
	PlayRules(Out, Tree, Total);
	CHECK(Total == 23);
	CHECK(Out.Digest() == "2b3a23cc134efe76");
}

TEST_CASE("A stage floor triggers its bound rule on the pass after an actor lands", "[Simulation]")
{
	FFloorFields Floor;
	Floor.Point0 = {-90,40};
	Floor.Point1 = {90,40};
	FAIFields Rule;
	Rule.Trigger = 2;
	Rule.TriggerLabel = "landing";
	Rule.Action = 6;
	Rule.ActionParamStr0 = "belt-r";
	FStageFields Stage;
	Stage.CamLimitMin = {-100,-100};
	Stage.CamLimitMax = {100,100};
	FItem Lane{EItemKind::Lane,{},0,FLaneFields{},{{EItemKind::Floor,"landing",0,Floor,{}},{EItemKind::AI,{},0,Rule,{}}}};
	FItemTree Tree{{},{EItemKind::StageTree,{},0,FStageTreeFields{},{{EItemKind::Stage,{},0,Stage,{Lane}}}}};
	FStageLayers Layers(Tree);
	auto Layout = BuildStageGeometry(Layers);
	REQUIRE(Layout);
	FStageRuleInputs Inputs;
	Inputs.Floors = &*Layout->Floors;
	FStageProgress Progress;
	Layers.StepRules(Inputs,Progress);
	CHECK_FALSE(Layers.BeltActive());
	Presentation::FStageActorBody Actor;
	Actor.Motion.Position = Actor.Motion.Previous = {0,24};
	Actor.Participates = true;
	Presentation::ResolveStageActorGround(*Layout,{&Actor,1},{});
	CHECK(Layout->Floors->IsOccupied(Layers.Find("landing")));
	Layers.StepRules(Inputs,Progress);
	CHECK(Layers.BeltActive());
	CHECK(Layers.BeltSpeed() == 10);
}

TEST_CASE("The Refined stage rules follow player and item state through both passes", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Paths = Tests::EnglishRefinedFiles(Found, ".osb");
	Tests::FOutcome Out;
	uint32 Total = 0;
	for (const auto& Path : Paths)
	{
		auto Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		auto Tree = ReadItemTree(*Bytes, ReleasePlatform(Release));
		REQUIRE(Tree);
		PlayRules(Out, *Tree, Total);
	}
	CHECK(Total == 292);
	CHECK(Out.Digest() == "10e2589b4641222a");
}
