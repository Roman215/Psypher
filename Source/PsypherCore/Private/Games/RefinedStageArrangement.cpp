#include "Games/RefinedStageScene.h"

#include "Games/RefinedSceneResource.h"
#include "Games/RefinedSpriteResource.h"
#include "Games/RefinedStageTalk.h"
#include "Simulation/Enemies/EnemyFactory.h"
#include "Simulation/Items/Restaurant.h"
#include "Simulation/MerchantAnimations.h"
#include "Simulation/Npcs/ItemBox.h"
#include "Simulation/Npcs/RestaurantCook.h"
#include "Simulation/Npcs/SceneSwitch.h"
#include "Simulation/Props/RestaurantBell.h"

#include <algorithm>
#include <functional>
#include <map>

namespace Psypher
{
	std::optional<FError> FRefinedStageScene::PrepareLessonFoes(const FGameFiles& Files)
	{
		if (!Visit || Round.Number != Lesson::Round)
		{
			return std::nullopt;
		}
		for (const Lesson::FFoe& Foe : Lesson::FoesOf(Visit->Lesson))
		{
			FCharacterFields Fields;
			Fields.ObjType = Foe.Type;
			Fields.VariType = Foe.Variant;
			const FRefinedActorAssets* Assets = RefinedActorAssets(Fields);
			if (Assets == nullptr)
			{
				return MakeError("No body for the lesson's foe " + std::to_string(Foe.Type));
			}
			auto Body = LoadBody(Files, *Assets);
			if (!Body) { return Body.Error(); }
			StageObjects->AddSummonedBody(Foe.Type, Foe.Variant, *Body->Sprites, Body->Picture);
		}
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::PrepareArrangement(const FGameFiles& Files)
	{
		if (!ArrangementTree || Map == nullptr || StageObjects->Arrangement() != nullptr)
		{
			return std::nullopt;
		}
		// The bodies its ordinary characters are made with (and those they may summon), each with its picture.
		std::map<std::pair<int32, int32>, const FSpriteAnimationSet*> Bodies;
		std::optional<FError> Failed;
		const auto Load = [&](const FCharacterFields& Character)
		{
			const FRefinedActorAssets* Assets = RefinedActorAssets(Character);
			if (Failed || Assets == nullptr || Bodies.contains({Character.ObjType, Character.VariType}))
			{
				return;
			}
			auto Body = LoadBody(Files, *Assets);
			if (!Body)
			{
				Failed = Body.Error();
				return;
			}
			StageObjects->AddArrangedBody(*Body->Sprites, Body->Picture);
			Bodies[{Character.ObjType, Character.VariType}] = Body->Sprites;
			Failed = LoadSummoned(Files, Character.ObjType);
		};
		const std::function<void(const FItem&)> Gather = [&](const FItem& Item)
		{
			const auto* Character = std::get_if<FCharacterFields>(&Item.Fields);
			if (Character != nullptr && !Character->Npc && !Character->StageChara)
			{
				Load(*Character);
				const std::optional<int32> Stronger = SecondGameVariant(Character->ObjType, Character->VariType);
				if (StageObjects->Settings().bSecondGame && Stronger)
				{
					FCharacterFields Other = *Character;
					Other.VariType = *Stronger;
					Load(Other);
				}
			}
			for (const FItem& Child : Item.Children)
			{
				Gather(Child);
			}
		};
		Gather(ArrangementTree->Root);
		if (Failed) { return Failed; }
		// The giants of the last battles would fill the radar.
		constexpr int32 Giants[] = {36, 38, 39, 40};
		Radar.bJammed = Radar.bJammed || std::ranges::any_of(Bodies, [&Giants](const auto& Body)
		{
			return std::ranges::find(Giants, Body.first.first) != std::end(Giants);
		});

		// Its waves prepared as the stage's start prepares them, for the round and what it remembers.
		FArrangementPreparation Preparation;
		Preparation.Round = Round.Number;
		Preparation.Player = Round.Character;
		Preparation.StageType = Map->StageType;
		Preparation.Map = Map;
		Preparation.RoundFlag0 = StageObjects->Settings().bRoundFlag0;
		Preparation.Expanded = StageObjects->Settings().bSecondGame;
		// The cook travels once his lesson is done and the story far enough for him and the item box; played by itself, a round
		// has both already.
		constexpr int32 LateEnough = 3;
		Preparation.Type16Enabled = !Game || (Visit && Visit->Lesson == Lesson::Cooking)
			|| FLessons::Done(*StageObjects->Player(), Lesson::Cooking);
		Preparation.Progress = Game ? Story.Chapter() : LateEnough;
		FStageEncounterSetting Setting;
		Setting.Map = Map;
		Setting.Portals = Portals;
		Setting.StageLevel = Level.First;
		Setting.Round = Round.Number;
		Setting.bRoundFlag0 = StageObjects->Settings().bRoundFlag0;
		Setting.bRoundFlag1 = StageObjects->Settings().bRoundFlag1;
		Setting.bLessonKept = Visit.has_value();
		Setting.Progress = &RoundMemory.Progress;
		Setting.Scores = &Scores;
		Setting.bBossDropAllowed = Story.StandsHere();
		Setting.Won = [this, Battle = RoundStages->Stages()[StageIndex].Battle](std::optional<int32> Grade)
		{
			RoundMemory.Win(Round.Character, Round.Number, Battle, Grade);
		};
		Setting.IsAreaMastered = [this] { return RoundMemory.IsMastered(Round.Character, Round.Number, *RoundStages); };
		if (auto Unprepared = PrepareSpeakers(Files, Setting)) { return Unprepared; }
		StageObjects->Arrange(FArrangementEncounter::Prepare(*ArrangementTree, Preparation, RoundMemory.Progress,
			StageObjects->Objects().Parameters(),
			Round.Options.Port.BelialTime.value_or(StageObjects->Settings().OwnWays.BelialTime),
			static_cast<uint8>(StageObjects->Settings().Difficulty), StageObjects->Objects().InLesson()), std::move(Setting),
			[Bodies](int32 Type, int32 Variant) -> const FSpriteAnimationSet*
			{
				const auto Found = Bodies.find({Type, Variant});
				return Found != Bodies.end() ? Found->second : nullptr;
			});
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::PrepareSpeakers(const FGameFiles& Files, FStageEncounterSetting& Setting)
	{
		std::map<std::pair<int32, int32>, const FSpriteAnimationSet*> Bodies;
		std::vector<FStageTalkScene> Scenes;
		std::optional<FError> Failed;
		// The travelling cook, who comes to a bell, speaks too.
		bool bCookComes = false;
		const std::function<void(const FItem&)> Gather = [&](const FItem& Item)
		{
			const auto* Character = std::get_if<FCharacterFields>(&Item.Fields);
			bCookComes = bCookComes || (Character != nullptr && !Character->Npc && Character->ObjType == FRestaurantBell::Type);
			const FRefinedActorAssets* Assets = !Failed && Character != nullptr && Character->Npc
				&& (FNpcSpeechAnimations::For(*Character) != nullptr || MerchantAppearance(*Character)
					|| FItemBox::Is(*Character) || FSceneSwitch::Is(*Character))
				? RefinedActorAssets(*Character) : nullptr;
			if (Assets != nullptr)
			{
				auto Body = LoadBody(Files, *Assets);
				if (!Body)
				{
					Failed = Body.Error();
					return;
				}
				StageObjects->AddArrangedBody(*Body->Sprites, Body->Picture);
				Bodies[{Character->ObjType, Character->VariType}] = Body->Sprites;
				Scenes.push_back({std::string(CharacterScenePath(*ArrangementTree, *Character)),
					MerchantAppearance(*Character).has_value()});
			}
			for (const FItem& Child : Item.Children)
			{
				Gather(Child);
			}
		};
		Gather(ArrangementTree->Root);
		// A town's table has its host waiting there, who speaks too.
		const std::optional<Restaurant::ETable> Table = Restaurant::TableOf(Map->StageType);
		const FSpriteAnimationSet* HostBody = nullptr;
		const FRefinedActorAssets* HostAssets = Table ? RefinedActorAssets(FRestaurantCook::HostRow(*Table)) : nullptr;
		if (!Failed && HostAssets != nullptr)
		{
			auto Body = LoadBody(Files, *HostAssets);
			if (!Body) { return Body.Error(); }
			StageObjects->AddArrangedBody(*Body->Sprites, Body->Picture);
			HostBody = Body->Sprites;
		}
		if (Failed || (Bodies.empty() && !bCookComes && HostBody == nullptr) || !CameraLayout.CharacterView) { return Failed; }

		if (bCookComes || HostBody != nullptr)
		{
			auto Kitchen = Animations.Load(Files, "GUI/REHD_Kitchin.mbs", EKept::ForScene);
			if (!Kitchen) { return Kitchen.Error(); }
			auto KitchenPicture = ScenePictures.Load(Files, "GUI/HD_Kitchin.ftx", EKept::ForScene);
			if (!KitchenPicture) { return KitchenPicture.Error(); }
			auto Dishes = Animations.Load(Files, "Character/REHD_Restaurant.mbs", EKept::ForScene);
			if (!Dishes) { return Dishes.Error(); }
			auto DishesPicture = ScenePictures.Load(Files, "Character/HD_Restaurant01.ftx", EKept::ForScene);
			if (!DishesPicture) { return DishesPicture.Error(); }
			auto CafeDishes = Animations.Load(Files, "Character/REHD_Cafe.mbs", EKept::ForScene);
			if (!CafeDishes) { return CafeDishes.Error(); }
			auto CafeDishesPicture = ScenePictures.Load(Files, "Character/HD_Cafe01.ftx", EKept::ForScene);
			if (!CafeDishesPicture) { return CafeDishesPicture.Error(); }
			StageObjects->SetKitchen({*Kitchen, *KitchenPicture, Heard()}, {*Dishes, *DishesPicture, Heard()},
				{*CafeDishes, *CafeDishesPicture, Heard()});
		}
		Setting.SpeakerBodies = [Bodies](int32 Type, int32 Variant) -> const FSpriteAnimationSet*
		{
			const auto Found = Bodies.find({Type, Variant});
			return Found != Bodies.end() ? Found->second : nullptr;
		};
		Setting.SpeakerScene = [Arrangement = ArrangementTree.get()](const FCharacterFields& Speaker)
		{
			return std::string(CharacterScenePath(*Arrangement, Speaker));
		};
		if (auto Unmade = PrepareSound(Files)) { return Unmade; }
		auto TalkFiles = LoadStageTalk(Files, Files.ReleaseId(), StageObjects->Objects().Parameters(),
			MapStageResources(*RoundTree, *Map).DialogueSheet, Scenes, Round.Options.bEnglishVoices,
			Round.Options.Port.Mends(EPortFix::WinterhornSpeech) ? EWinterhornSpeech::RestoreTalkCommands : EWinterhornSpeech::AsAuthored);
		if (!TalkFiles) { return TalkFiles.Error(); }
		auto Interface = Animations.Load(Files, "GUI/REHD_Interface.mbs");
		if (!Interface) { return Interface.Error(); }
		auto InterfacePicture = ScenePictures.Load(Files, "GUI/HD_Interface.ftx");
		if (!InterfacePicture) { return InterfacePicture.Error(); }
		auto FontPicture = ScenePictures.Load(Files, "HD_font_b.ftx");
		if (!FontPicture) { return FontPicture.Error(); }
		auto Conversations = std::make_unique<Presentation::FStageConversations>(StageObjects->Objects(),
			std::move(*TalkFiles), Sound->Owner(), *CameraLayout.CharacterView);
		Conversations->SetPictures({*Interface, *InterfacePicture, *FontPicture});
		Conversations->bSpeakersAnswer = RoundStages->Stages()[StageIndex].IsPeaceful();
		StageObjects->SetTalk(std::move(Conversations));
		if (HostBody != nullptr)
		{
			FRestaurantCook::Open(StageObjects->Objects(), *HostBody, *Table, Round.Character);
		}
		return std::nullopt;
	}
}
