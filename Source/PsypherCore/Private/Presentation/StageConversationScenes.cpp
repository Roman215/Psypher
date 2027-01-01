#include "Presentation/StageConversations.h"

#include "Formats/ItemTree.h"
#include "Simulation/NpcTalk.h"
#include "Simulation/Npcs/SceneSwitch.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/LogicalInputs.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher::Presentation
{
	namespace
	{
		/** The player's appearance and poses by her character's variant. */
		std::optional<FConversationPlayerAppearance> AppearanceOf(const FRefinedPlayer& Player, bool bSkipOpening)
		{
			FCharacterFields Row;
			Row.ObjType = Player.ObjectType;
			Row.VariType = Player.Variant;
			return FConversationPlayerAppearance::For(Row, bSkipOpening);
		}
	}

	FStageConversations::FHeldScene* FStageConversations::HoldScene(const FRefinedNpc& Speaker)
	{
		const auto Script = Files.Scripts.find(Speaker.ScenePath());
		if (Script == Files.Scripts.end() || Script->second.Scene.Script.Pages.empty())
		{
			return nullptr;
		}
		std::unique_ptr<FHeldScene>& Scene = Held[&Speaker];
		Scene = std::make_unique<FHeldScene>(++Scenes, &Script->second,
			FNpcConversationEntry(Script->second.Scene.Script.Pages.front(), Speaker.SceneName()), std::nullopt);
		return Scene.get();
	}

	void FStageConversations::ReadScene(FRefinedNpc& Speaker)
	{
		if (const FHeldScene* Scene = HoldScene(Speaker))
		{
			const FScenePage& Page = Scene->Script->Scene.Script.Pages.front();
			Speaker.HeadSlot = SceneTalkTrackSlot(Page, Speaker.SceneName());
			PlayerSlot = SceneTalkTrackSlot(Page, "player");
		}
	}

	void FStageConversations::StartScene(const FRefinedNpc& Speaker, float Direction)
	{
		if (const auto Found = Held.find(&Speaker); Found != Held.end())
		{
			StartPage(*Found->second, Direction, true);
		}
	}

	void FStageConversations::StepOpening(FRefinedNpc& Speaker, FTaskSequence& Sequence)
	{
		FRefinedPlayer* Player = StagePlayer();
		if (Player == nullptr)
		{
			return;
		}
		if (Sequence.Steps()[1] == 0 && Sequence.OnEntry(1))
		{
			if (HoldScene(Speaker) == nullptr)
			{
				return;
			}
		}
		const auto Found = Held.find(&Speaker);
		if (Found == Held.end() || !Found->second->Entry)
		{
			return;
		}
		struct FOpening final : INpcConversationEntryStage
		{
			FOpening(FStageConversations& InTalks, FHeldScene& InScene, const FRefinedNpc& InSpeaker)
				: Talks(InTalks), Scene(InScene), Speaker(InSpeaker) {}
			void BindPlayer(int8 Slot) override { Talks.PlayerSlot = Slot; }
			void FrameSpeaker() override { Talks.Objects.FrameWithPlayer(Speaker.Body.Motion.Position); }
			void StartPage(float Direction) override { Talks.StartPage(Scene, Direction); }
			FStageConversations& Talks;
			FHeldScene& Scene;
			const FRefinedNpc& Speaker;
		};
		FOpening Opening(*this, *Found->second, Speaker);
		FNpcConversationEntry& Entry = *Found->second->Entry;
		FStageSceneActor& Actor = ActorOf(Speaker);
		Actor.Load();
		Entry.ActiveSlot = Speaker.HeadSlot;
		Entry.TurnPending = Speaker.bTurned;
		Entry.Step(Sequence, Actor, Speaker.Speech(), {Player->Facing(), Speaker.Speech().BrakingFactor(), Player->Action(),
			Speaker.Kind(), Objects.Camera().Sequence.HoldingFocus()}, Opening);
		Speaker.HeadSlot = Entry.ActiveSlot;
		Speaker.bTurned = Entry.TurnPending;
		Actor.Store();
	}

	bool FStageConversations::Mends(EPortFix Fix) const { return Objects.Settings.Options.Port.Mends(Fix); }

	FSceneDialogueText FStageConversations::TextOf(const FStageTalkScript& Script) const
	{
		const std::span<const std::string> StageLines = Files.Lines ? std::span(*Files.Lines) : std::span<const std::string>{};
		return {Script.bWorldLines || Files.Lines.has_value(), Script.bWorldLines ? std::span(Files.WorldLines) : StageLines,
			Script.Lines, Files.Letters, Files.Style, EBalloonOffsets::ExtendedMarkers, Simulation::EMultiplyAdd::Rounded,
			{}, Mends(EPortFix::ShortLines) ? EShortSpeechLifetime::UntilNextLine : EShortSpeechLifetime::AuthoredCountdown};
	}

	void FStageConversations::StartPage(FHeldScene& Scene, float Direction, bool bLetsPlayerGo)
	{
		LoadCast();
		ISceneDialogueStage& Stage = *this;
		Scene.Page.emplace(Scene.Script->Scene.Script.Pages.front(), TextOf(*Scene.Script), Stage, Balloons, Sound, Objects.Random(),
			FScenePageEntry{Scene.Id, 0, EScenePageKind::Conversation, Direction, 0.0f, true, Objects.Settings.Options.bEnglishVoices,
				Scene.Script->Scene.HasPlayerTrack, bLetsPlayerGo});
		StoreCast();
	}

	void FStageConversations::StepScene(FRefinedNpc& Speaker)
	{
		const auto Found = Held.find(&Speaker);
		if (Found == Held.end() || !Found->second->Page || !Found->second->Page->Playing())
		{
			return;
		}
		LoadCast();
		const bool bSkip = PageInputs != nullptr && PageInputs->Pressed(ELogicalInput::MenuConfirm);
		const bool bCancel = PageInputs != nullptr && PageInputs->Pressed(ELogicalInput::MenuCancel);
		Found->second->Page->UpdateTask(Objects.Paused(), bSkip,
			Mends(EPortFix::LateKeys) ? ESceneCueTiming::CorrectOutOfOrder : ESceneCueTiming::Authored, bCancel);
		StoreCast();
	}

	void FStageConversations::HoldSwitch(const FSceneSwitch& Switch)
	{
		const auto Script = Files.Scripts.find(Switch.ScenePath());
		if (Script == Files.Scripts.end() || Script->second.Scene.Script.Pages.empty())
		{
			return;
		}
		const FRefinedSceneResource& Resource = Script->second.Scene;
		std::unique_ptr<FHeldScene>& Scene = Held[&Switch];
		Scene = std::make_unique<FHeldScene>(++Scenes, &Script->second, std::nullopt, std::nullopt);
		LoadCast();
		ISceneDialogueStage& Stage = *this;
		Scene->Page.emplace(Resource, TextOf(Script->second), Stage, Balloons, Sound, Objects.Random(),
			FScenePageEntry{Scene->Id, 0, EScenePageKind::Switch, 1.0f, 0.0f, true, Objects.Settings.Options.bEnglishVoices,
				Resource.HasPlayerTrack});
		StoreCast();
	}

	bool FStageConversations::BeginsByItself(const FSceneSwitch& Switch) const
	{
		const auto Found = Held.find(&Switch);
		return Found != Held.end() && !Found->second->Script->Scene.HasPlayerTrack;
	}

	void FStageConversations::RequestPage(const FSceneSwitch& Switch)
	{
		if (const auto Found = Held.find(&Switch); Found != Held.end())
		{
			LoadCast();
			Found->second->Page->RequestSwitch();
			StoreCast();
		}
	}

	bool FStageConversations::CancelScene(FRefinedNpc& Speaker)
	{
		const FRefinedNpc* Holder = HolderOf(ActorOf(Speaker));
		if (Holder == nullptr || PageInputs == nullptr || !PageInputs->Pressed(ELogicalInput::MenuCancel))
		{
			return false;
		}
		const auto Found = Held.find(Holder);
		LoadCast();
		Found->second->Page->End();
		if (Holder->AsSwitch() != nullptr)
		{
			Held.erase(Found);
		}
		StoreCast();
		return true;
	}

	void FStageConversations::StepPlayerOpening(FRefinedPlayer& Player, FTaskSequence& Sequence)
	{
		const auto Appearance = AppearanceOf(Player, bSkipOpening);
		if (!Appearance)
		{
			return;
		}
		FStageSceneActor& Actor = ActorOf(Player);
		Actor.Load();
		PlayerEntry.Step(Sequence, Actor, {Targets(), Appearance->Character, PlayerSlot, bSkipOpening}, Appearance->Poses,
			Objects.Parameters());
		Actor.Store();
	}

	void FStageConversations::StepPlayerLeaving(FRefinedPlayer& Player, FTaskSequence& Sequence)
	{
		const auto Appearance = AppearanceOf(Player, bSkipOpening);
		if (!Appearance)
		{
			return;
		}
		struct FLeaving final : IPlayerConversationExitStage
		{
			FLeaving(FRefinedObjects& InObjects, FLogicalInputs* InInputs) : Objects(InObjects), Inputs(InInputs) {}
			void ReleaseConversationFocus() override { Objects.Camera().Sequence.ReleaseFocus(); }
			void SuppressControllerInput(uint8 Input) override
			{
				if (Inputs != nullptr)
				{
					Inputs->Suppress(static_cast<ELogicalInput>(Input));
				}
			}
			FRefinedObjects& Objects;
			FLogicalInputs* Inputs;
		};
		FLeaving Leaving(Objects, PageInputs);
		FStageSceneActor& Actor = ActorOf(Player);
		Actor.Load();
		StepPlayerConversationExit(Sequence, Actor, *Appearance, {Interaction, bSkipOpening, Player.InFrogForm()}, Leaving);
		Actor.Store();
	}

	void FStageConversations::StepPlayerTalk(FRefinedPlayer& Player)
	{
		if (const auto Appearance = AppearanceOf(Player, bSkipOpening))
		{
			FStageSceneActor& Actor = ActorOf(Player);
			Actor.Load();
			Actor.DispatchTalk(*Appearance);
			Actor.Store();
		}
	}
}
