#include "Presentation/StageConversations.h"

#include "Formats/ItemTree.h"
#include "Presentation/DisplayList.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/NpcTalk.h"
#include "Simulation/Npcs/SceneSwitch.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/LogicalInputs.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher::Presentation
{
	namespace
	{
		/** The view the speakers' balloons and marks are drawn in. */
		constexpr uint32 SpeechView = FNpcIndicatorFrame::View;
		constexpr int32 LastSpokenKind = 4;
	}

	FStageConversations::FStageConversations(FRefinedObjects& InObjects, FStageTalkFiles InFiles, FRefinedSound& InSound,
		uint32 InStageView)
		: Objects(InObjects), Files(std::move(InFiles)), Sound(InSound), DrawnView(InStageView)
	{
	}

	FStageConversations::~FStageConversations() = default;

	FRefinedPlayer* FStageConversations::StagePlayer() const
	{
		FRefinedObject* Found = Objects.Player();
		return Found != nullptr ? Found->AsPlayer() : nullptr;
	}

	FStageSceneActor& FStageConversations::ActorOf(FRefinedObject& Object)
	{
		std::unique_ptr<FStageSceneActor>& Found = Actors[&Object];
		if (!Found)
		{
			Found = std::make_unique<FStageSceneActor>(Object, DrawnView);
			if (const FRefinedNpc* Npc = Object.AsNpc())
			{
				Found->ExitMode = Npc->Interaction().Kind;
				if (!Npc->SceneName().empty())
				{
					Found->Name = Npc->SceneName();
				}
				if (Npc->ShowsCoins())
				{
					Found->Commands = ESceneCommandTable::Meril;
				}
			}
			else if (Object.IsPlayer())
			{
				// Her balloons find her by it.
				Found->Name = "player";
			}
		}
		return *Found;
	}

	void FStageConversations::LoadCast()
	{
		Cast.clear();
		Objects.ForEach([this](FRefinedObject& Object)
		{
			if (!Object.Ended() && (Object.AsNpc() != nullptr || &Object == Objects.Player()))
			{
				FStageSceneActor& Actor = ActorOf(Object);
				Actor.Load();
				Cast.push_back(&Actor);
			}
		});
	}

	void FStageConversations::StoreCast()
	{
		for (FStageSceneActor* Actor : Cast)
		{
			Actor->Store();
		}
	}

	std::optional<uint32> FStageConversations::FindActor(std::string_view Name)
	{
		for (uint32 Id = 0; Id < Cast.size(); ++Id)
		{
			if (Cast[Id]->Name == Name)
			{
				return Id;
			}
		}
		if (Effects.Name == Name)
		{
			return static_cast<uint32>(Cast.size());
		}
		// A name no one on the stage bears is the player's.
		return Player();
	}

	std::optional<uint32> FStageConversations::Player() const
	{
		for (uint32 Id = 0; Id < Cast.size(); ++Id)
		{
			if (Cast[Id]->Object().IsPlayer())
			{
				return Id;
			}
		}
		return std::nullopt;
	}

	FSceneDialogueActor& FStageConversations::Actor(uint32 Id)
	{
		if (Id < Cast.size())
		{
			return *Cast[Id];
		}
		return Effects;
	}

	FRefinedView FStageConversations::StageView() const
	{
		const FStageCameraLayout& Stage = Objects.Stage();
		return {Objects.Camera().Pose().X, Stage.Loop, Stage.StageWidth, Stage.FloorReach};
	}

	float FStageConversations::CameraZoom() const { return Objects.CameraZoom(); }

	const Simulation::FMatrix44& FStageConversations::InversePixels(uint32 ActorLayer) const
	{
		static constexpr Simulation::FMatrix44 Unpublished = Simulation::FMatrix44::Identity();
		return ActorLayer < InverseViews.size() ? InverseViews[ActorLayer] : Unpublished;
	}

	void FStageConversations::SetViews(const FDisplayList& List)
	{
		InverseViews.clear();
		for (const FViewSettings& View : List.Settings)
		{
			InverseViews.push_back(Simulation::Invert(View.Pixels));
		}
		if (SpeechView < List.Settings.size())
		{
			SpeechMatrix = List.Settings[SpeechView].Pixels;
		}
	}

	std::vector<FConversationTarget> FStageConversations::Targets() const
	{
		std::vector<FConversationTarget> Found;
		Objects.ForEach([&Found](FRefinedObject& Object)
		{
			if (const FRefinedNpc* Npc = Object.AsNpc(); Npc != nullptr && !Object.Ended())
			{
				Found.push_back({Npc->Interaction().Kind, Npc->Action(), Npc->Body.Motion.Position[0],
					static_cast<float>(Npc->Interaction().Range)});
			}
		});
		return Found;
	}

	bool FStageConversations::Poll(FRefinedPlayer& Player, const FLogicalInputs& Inputs)
	{
		LoadCast();
		std::vector<FInteractionNpc> Speakers;
		for (uint32 Id = 0; Id < Cast.size(); ++Id)
		{
			const FRefinedNpc* Npc = Cast[Id]->Object().AsNpc();
			if (Npc == nullptr || Npc->Interaction().Kind < 1 || LastSpokenKind < Npc->Interaction().Kind)
			{
				continue;
			}
			const FSceneSwitch* Switch = Npc->AsSwitch();
			const FHeldScene* Scene = Switch != nullptr ? SwitchScene(Id) : nullptr;
			if (Switch != nullptr && Scene == nullptr)
			{
				continue;
			}
			FInteractionNpc& Speaker = Speakers.emplace_back();
			if (Switch != nullptr)
			{
				Speaker.Switch = FInteractionSwitch{Scene->Script->Scene.HasPlayerTrack, Switch->Triggered(), Scene->Page->Playing(),
					Scene->Page->SwitchCycle().InConversation()};
			}
			Speaker.Actor = Id;
			Speaker.Target = {Npc->Interaction().Kind, Npc->Action(), Npc->Body.Motion.Position[0],
				static_cast<float>(Npc->Interaction().Range)};
			Speaker.Y = Npc->Body.Motion.Position[1];
			Speaker.Facing = Npc->Facing();
			Speaker.NpcType = Npc->Kind();
			Speaker.TalkDisabled = Npc->Silent();
			Speaker.RequiresOppositeFacing = Npc->SpeaksFaceToFace();
		}
		FPlayerInteractionInput Her;
		Her.Position = Player.Body.Motion.Position;
		Her.Facing = Player.Facing();
		Her.Action = Player.Action();
		Her.Character = static_cast<EConversationPlayer>(Player.Character);
		Her.CanInteract = Player.Grounded();
		Her.OswaldBlocked = Player.PoweredUp();
		Her.MercedesSelection = Player.InFlight() ? -1 : 0;
		constexpr uint32 SpeakersAnswer = 1u << 2;
		Her.SceneFlags = bSpeakersAnswer ? SpeakersAnswer : 0;
		Her.Pressed = Inputs.Pressed(ELogicalInput::Interact);
		return Interactions.Poll(Her, Speakers, StageView(), Objects.Parameters(), Interaction, *this);
	}

	void FStageConversations::HighlightNpc(uint32 Id)
	{
		Cast[Id]->Object().AsNpc()->Mark.Highlight();
	}

	FStageConversations::FHeldScene* FStageConversations::SwitchScene(uint32 Id)
	{
		const auto Found = Held.find(Cast[Id]->Object().AsNpc());
		return Found != Held.end() ? Found->second.get() : nullptr;
	}

	void FStageConversations::HighlightSwitchCast(uint32 Id)
	{
		for (const FSceneTrack& Track : SwitchScene(Id)->Script->Scene.Script.Pages.front().Tracks)
		{
			const std::optional<uint32> Named = FindActor(Track.Actor);
			FRefinedNpc* Npc = Named && *Named < Cast.size() ? Cast[*Named]->Object().AsNpc() : nullptr;
			if (Npc != nullptr && 2 <= Npc->Interaction().Kind && Npc->Interaction().Kind <= LastSpokenKind)
			{
				Npc->Mark.Highlight();
			}
		}
	}

	void FStageConversations::RequestSwitchPage(uint32 Id)
	{
		SwitchScene(Id)->Page->RequestSwitch();
		StoreCast();
	}

	void FStageConversations::BindSwitchPlayerSlot(uint32 Id)
	{
		PlayerSlot = SceneTalkTrackSlot(SwitchScene(Id)->Script->Scene.Script.Pages.front(), "player");
	}

	void FStageConversations::RequestNpcAction(uint32 Id, uint16 Action)
	{
		Cast[Id]->RequestAction(static_cast<uint8>(Action));
	}

	void FStageConversations::EnterPlayerConversation()
	{
		if (const auto Her = FStageConversations::Player())
		{
			Cast[*Her]->RequestAction(NpcAction::Opening);
		}
	}

	int32 FStageConversations::CommandValue(const FRefinedNpc& Speaker) const
	{
		const auto Found = Actors.find(&Speaker);
		return Found != Actors.end() && Found->second->Command ? Found->second->Command->FirstInteger : 0;
	}

	void FStageConversations::Forget(const FRefinedObject& Gone)
	{
		if (const auto Found = Held.find(static_cast<const FRefinedNpc*>(&Gone)); Found != Held.end())
		{
			LoadCast();
			Held.erase(Found);
			StoreCast();
		}
		std::erase_if(Cast, [&Gone](const FStageSceneActor* Actor) { return &Actor->Object() == &Gone; });
		Actors.erase(&Gone);
	}

	uint32 FStageConversations::SceneClock(const FRefinedNpc& Speaker) const
	{
		const auto Found = Held.find(&Speaker);
		return Found != Held.end() && Found->second->Page ? Found->second->Page->Clock() : 0;
	}

	bool FStageConversations::ScenePlays(const FRefinedNpc& Speaker) const
	{
		const auto Found = Held.find(&Speaker);
		return Found != Held.end() && Found->second->Page && Found->second->Page->Playing();
	}

	const FRefinedNpc* FStageConversations::HolderOf(const FStageSceneActor& Actor) const
	{
		for (const auto& [Holder, Scene] : Held)
		{
			if (Actor.Scene == Scene->Id && Scene->Page && Scene->Page->Playing())
			{
				return Holder;
			}
		}
		return nullptr;
	}

	bool FStageConversations::PlaysInScene(const FRefinedNpc& Speaker) const
	{
		const auto Found = Actors.find(&Speaker);
		return Found != Actors.end() && HolderOf(*Found->second) != nullptr;
	}

	void FStageConversations::UpdateBalloons()
	{
		Balloons.RemoveEnded();
		Balloons.Update();
	}

	void FStageConversations::DrawBalloons(FDisplayList& List)
	{
		LoadCast();
		const std::optional<uint32> Font = Pictures ? std::optional(Pictures->FontPicture) : std::nullopt;
		FSceneBalloonStyle Style = Files.Style;
		Style.Shapes.CopyOpacity = Mends(EPortFix::BalloonEdges) ? EBalloonCopyOpacity::PerRound : EBalloonCopyOpacity::SharedFinal;
		Balloons.Paint(List, *this, Objects.Settings.Options.Balloons, Style, Font, Simulation::EMultiplyAdd::Rounded);
	}

	void FStageConversations::DrawMarks(FDisplayList& List)
	{
		if (!Pictures || Pictures->Interface == nullptr)
		{
			return;
		}
		Objects.ForEach([this, &List](FRefinedObject& Object)
		{
			FRefinedNpc* Npc = Object.AsNpc();
			if (Npc == nullptr || Object.Ended())
			{
				return;
			}
			Simulation::FSprite& Sprite = Npc->MarkSprite;
			if (Sprite.Set == nullptr)
			{
				Sprite.Set = Pictures->Interface;
				Sprite.Flags = Simulation::SpriteFlags::Playing;
				Sprite.DisplayList = static_cast<int16>(SpeechView);
				Sprite.SetAnimation(Npc->MarkAnimation, 0.0f, nullptr);
			}
			const std::optional<FNpcIndicatorFrame>& Mark = Npc->MarkDrawn();
			if (!Mark)
			{
				return;
			}
			Sprite.Colours[0] = {255, 255, 255, Mark->Alpha};
			Sprite.Matrix.Rows[3][0] = Mark->SpritePosition[0];
			Sprite.Matrix.Rows[3][1] = Mark->SpritePosition[1];
			Sprite.Pose();
			QueueSpriteDraws(List, Sprite, {}, Pictures->InterfacePicture);
			Sprite.Step(nullptr);
		});
	}
}
