#include "Presentation/SceneDialoguePage.h"

#include "Games/RefinedSceneResource.h"
#include "Sound/RefinedSound.h"

#include <bit>

namespace Psypher::Presentation
{
	namespace
	{
		uint8 ExitAction(const FSceneDialogueActor& Actor, EScenePageKind Kind)
		{
			if (Kind == EScenePageKind::Scripted) { return 0x5a; }
			if (Actor.UsesRecoveryAction) { return 0x5c; }
			if (Kind == EScenePageKind::Switch) { return 7; }
			if (Actor.ExitMode == 3) { return 0x87; }
			return Actor.ExitMode == 2 ? 0x5c : 0x5a;
		}
	}

	FSceneDialoguePage::FSceneDialoguePage(const FScenePage& InPage, FSceneDialogueText InText,
		ISceneDialogueStage& InStage, FSceneBalloonTasks& InBalloons, FRefinedSound& InSound,
		Simulation::FMersenneTwister& InRandom, FScenePageEntry InEntry, FSceneDialogueContinuation Previous)
		: FSceneDialoguePage(InText, InStage, InBalloons, InSound, InRandom, InEntry)
	{
		Stack = Previous.Stack;
		Enter(InPage, Previous.RestartVoice);
	}

	FSceneDialoguePage::FSceneDialoguePage(FSceneDialogueText InText, ISceneDialogueStage& InStage,
		FSceneBalloonTasks& InBalloons, FRefinedSound& InSound, Simulation::FMersenneTwister& InRandom,
		FScenePageEntry InEntry)
		: Text(InText), Stage(InStage), Balloons(InBalloons), Sound(InSound), Random(InRandom), Stack{},
		  Entry(InEntry), Cycle(InEntry.SceneId)
	{}

	FSceneDialoguePage::FSceneDialoguePage(const FRefinedSceneResource& Resource, FSceneDialogueText InText,
		ISceneDialogueStage& InStage, FSceneBalloonTasks& InBalloons, FRefinedSound& InSound,
		Simulation::FMersenneTwister& InRandom, FScenePageEntry InEntry)
		: FSceneDialoguePage(InText, InStage, InBalloons, InSound, InRandom, InEntry)
	{
		SwitchScript = &Resource.Script;
		Entry.Kind = EScenePageKind::Switch;
		Entry.HasPlayerTrack = Resource.HasPlayerTrack;
		RequestSwitch();
	}

	void FSceneDialoguePage::RequestSwitch()
	{
		if (SwitchScript) { Cycle.Request(*this, *SwitchScript, Stage.Interaction); }
	}

	void FSceneDialoguePage::StartPage(uint16 Index, bool PositionActors)
	{
		Entry.PageIndex = Index;
		Entry.PositionActors = PositionActors;
		Entry.DelayTicks = 0;
		Enter(SwitchScript->Pages[Index], Playback.VoiceRestartPending());
	}

	void FSceneDialoguePage::Enter(const FScenePage& Data, bool RestartVoice)
	{
		Playback = FScenePagePlayback(Data, RestartVoice);
		Page = &Data;
		Ended = false;
		VoiceX = 0;
		StartDelay = std::bit_cast<int32>(static_cast<uint32>(Entry.DelayTicks) + 1u);
		unsigned Contributors = 0;
		for (std::size_t I = 0; I < Data.Tracks.size(); ++I)
		{
			const auto& Track = Data.Tracks[I];
			const auto Actor = FindActor(Track.Actor);
			if (!Actor) { continue; }
			auto& Performer = Stage.Actor(*Actor);
			Playback.TrackStates()[I].Layer = static_cast<uint8>(Performer.Layer);
			Performer.Scene = Entry.SceneId;
			Performer.RequestAction(0x5a);
			if (Entry.PositionActors && (Data.Flags & 1))
			{
				Performer.Motion.Position = {Track.X, Track.Y};
				Performer.Turn((Track.Flags & 1) ? -Entry.Direction : Entry.Direction);
			}
			if (Performer.CountsForVoice) { VoiceX += Performer.Motion.Position[0]; ++Contributors; }
		}
		if (Contributors > 1) { VoiceX /= static_cast<float>(Contributors); }
		if (Entry.Kind != EScenePageKind::Scripted)
		{
			Balloons.EndAll();
			Stage.Interaction.ConversationStarted = Entry.Kind == EScenePageKind::Conversation;
		}
		if (auto Cue = ScenePageVoice(Data.Sound, 0, Entry.Kind == EScenePageKind::Switch ? std::optional(VoiceX) : std::nullopt))
		{
			StartVoice(*Cue, false);
		}
		Sequence.SetStep(0, 1);
	}

	FSceneDialoguePage::~FSceneDialoguePage()
	{
		End();
		if (SwitchScript) { Cycle.Release(Stage.Interaction); }
	}

	void FSceneDialoguePage::StartVoice(const FSceneVoiceCue& Cue, bool Restart)
	{
		Sound.PlayVoice(Cue.Number, true, Cue.StartMilliseconds, Entry.EnglishVoices);
		if (Restart) { Balloons.EndAll(); }
		if (Cue.StageX) { Sound.PlaceVoicesAt(*Cue.StageX); }
		else { Sound.StopPlacingVoices(); }
		if (Restart) { Sound.ResumeVoice(); }
	}

	bool FSceneDialoguePage::UpdateTask(bool Suspended, bool SkipPressed, ESceneCueTiming Timing, bool CancelPressed)
	{
		bool Playing = !Ended;
		if (Playback.WaitingDuringSkip() && Sequence.Steps()[0] != 3)
		{
			// Finish the suspended call before entering the replacement page's startup step.
			Playing = Step(Suspended, false, Timing, CancelPressed);
			if (Playback.WaitingDuringSkip()) { return Playing; }
		}
		Sequence.Update([&](ESequencePhase Phase) {
			if (Phase == ESequencePhase::Step)
			{
				if (Sequence.Steps()[0] == 1)
				{
					if (StartDelay > 0) { --StartDelay; }
					else { Sequence.SetStep(0, 3); }
				}
				else if (Sequence.Steps()[0] == 3)
				{
					Playing = Step(Suspended, SkipPressed, Timing, CancelPressed);
					return !Playback.WaitingDuringSkip();
				}
			}
			return true;
		});
		return Playing;
	}

	bool FSceneDialoguePage::Step(bool Suspended, bool SkipPressed, ESceneCueTiming Timing, bool CancelPressed)
	{
		if (Ended) { return false; }
		const bool Running = Playback.Step(*this, {Suspended, Sound.IsVoicePreparing(), SkipPressed, Timing, CancelPressed});
		return !Ended && Running;
	}

	bool FSceneDialoguePage::PageVoicePreparing() const { return Sound.IsVoicePreparing(); }

	bool FSceneDialoguePage::FinishPagePass(EScenePageStop Reason, bool PastEnd, bool CancelPressed)
	{
		if (Reason == EScenePageStop::MissingActor) { End(); return false; }
		if (Reason == EScenePageStop::Skipped || (PastEnd && Entry.Kind != EScenePageKind::Switch))
		{
			End();
		}
		if (SwitchScript) { Cycle.FinishPass(*this, *SwitchScript, Stage.Interaction, PastEnd, CancelPressed); }
		return !Ended;
	}

	void FSceneDialoguePage::RewindWaitingPage()
	{
		if (!Ended && Entry.Kind == EScenePageKind::Switch && Playback.StopReason() == EScenePageStop::Exhausted)
		{
			Playback.Rewind();
		}
	}

	void FSceneDialoguePage::End(bool KeepSpeech)
	{
		if (Ended) { return; }
		for (std::size_t I = 0; I < Page->Tracks.size(); ++I)
		{
			if (auto Id = FindActor(Page->Tracks[I].Actor))
			{
				auto& Actor = Stage.Actor(*Id);
				Actor.Layer = Playback.TrackStates()[I].Layer;
				Actor.Motion.Velocity = {};
				Actor.Scene.reset();
				if (Entry.Kind == EScenePageKind::Conversation && Entry.RequestPlayerExit && Actor.UsesRecoveryAction)
				{
					Stage.Interaction.PlayerExitRequested = true;
				}
				Actor.RequestAction(ExitAction(Actor, Entry.Kind));
			}
		}
		if (Entry.HasPlayerTrack && Stage.Interaction.CurrentSwitch == Entry.SceneId)
		{
			const auto Player = Stage.Player();
			if (Player && Stage.Actor(*Player).CurrentAction == 0x5a) { Stage.Actor(*Player).RequestAction(0x5c); }
		}
		if (!KeepSpeech) { CloseBalloonsAndStopVoice(); }
		Ended = true;
		Playback.ClearSkipStops();
		Sequence.SetStep(0, 2);
	}

	std::optional<uint32> FSceneDialoguePage::FindActor(std::string_view Name) { return Stage.FindActor(Name); }
	void FSceneDialoguePage::SetDeferredAnimation(uint32 Actor, int16 Animation, bool KeepFrame)
	{
		ApplyDeferredSceneAnimation(Stage.Actor(Actor), Animation, KeepFrame);
	}
	void FSceneDialoguePage::ResumePageVoice() { Sound.ResumeVoice(); }
	void FSceneDialoguePage::CloseBalloonsAndStopVoice()
	{
		Balloons.EndAll();
		Sound.StopVoice(-1);
	}

	void FSceneDialoguePage::StepTrack(uint32 Actor, uint16 Index, const FSceneTrack& Track, FSceneTrackPlayback& State,
		const FSceneTrackTick& Tick)
	{
		auto& Performer = Stage.Actor(Actor);
		if (Tick.Key)
		{
			FSceneCommandContext Context;
			Context.Direction = Entry.Direction;
			Context.OriginX = Entry.OriginX;
			Context.PlayerRelativeScene = Entry.Kind == EScenePageKind::Switch;
			Context.ActorFacing = Performer.Facing;
			if (auto Player = Stage.Player())
			{
				Context.PlayerLayer = Stage.Actor(*Player).Layer;
				Context.ActorIsPlayer = *Player == Actor;
			}
			const auto& Key = Track.Keys[*Tick.Key];
			if (Key.Kind == ESceneKeyKind::Balloon || Key.Kind == ESceneKeyKind::UncheckedBalloon)
			{
				Speak(Actor, Key, Tick, Context);
			}
			else
			{
				const auto Result = ApplyRefinedSceneActorKey(Track, {Entry.PageIndex, Index, *Tick.Key},
					State, Performer.Motion, Performer, Performer.Commands, Context);
				if (Result.StoredCommand) { Performer.Command = Result.StoredCommand; }
				if (Result.Layer) { Performer.Layer = *Result.Layer; }
				if (Result.Facing) { Performer.Turn(*Result.Facing); }
				if (Result.Action) { Performer.RequestAction(*Result.Action); }
			}
		}
		if (State.MoveKey)
		{
			AdvanceRefinedSceneActorMove(Track, State, Performer.Motion, Performer, Performer.AnimationMarked,
				Performer.Animation, Stage.StageView(), Text.Arithmetic);
		}
	}

	void FSceneDialoguePage::Speak(uint32 Actor, const FSceneKey& Key, const FSceneTrackTick& Tick,
		const FSceneCommandContext& Context)
	{
		const auto Line = PrepareSceneLine(Key, Context, Text.HasSheetName, Text.Messages.size(), Tick.RestartVoice,
			Page->Sound, Tick.Clock, VoiceX);
		if (Line.Voice) { StartVoice(*Line.Voice, true); }
		if (!Line.Balloon) { return; }
		const auto Index = static_cast<std::size_t>(Line.Balloon->Message);
		auto Widget = OpenSceneBalloon(*Line.Balloon, Index < Text.Messages.size() ? Text.Messages[Index] : std::string{},
			Text.Letters, Text.Style, Stage.CameraZoom(), Random, Text.Arithmetic, Text.Palette);
		Widget.Place(*Line.Balloon, Stage.MeasureSpeaker(Actor, Text.Arithmetic), Index < Text.Layouts.size() ? &Text.Layouts[Index] : nullptr,
			Stack, Text.Offsets, Text.Arithmetic);
		Balloons.Open(std::move(Widget), Stage.Actor(Actor).Name, Text.ShortLines);
	}
}
