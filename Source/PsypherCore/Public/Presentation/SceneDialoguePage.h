#pragma once

#include "Presentation/SceneBalloonTasks.h"
#include "Simulation/SceneActorPlayback.h"
#include "Simulation/ScenePagePlayback.h"
#include "Simulation/SceneSwitchCycle.h"
#include "Simulation/TaskSequence.h"

namespace Psypher { class FRefinedSound; struct FRefinedSceneResource; }

namespace Psypher::Presentation
{
	enum class EScenePageKind { Conversation, Switch, Scripted };

	/** The stage actor's scene state. Its action and animation methods belong to the character. */
	class FSceneDialogueActor : public ISceneActorAnimations
	{
	public:
		std::optional<std::string> Name;
		std::optional<uint32> Scene;
		std::optional<FSceneActorCommand> Command;
		ESceneCommandTable Commands = ESceneCommandTable::None;
		FSceneActorMotion Motion;
		FBalloonBounds DamageBounds{100000,100000,-100000,-100000};
		uint32 Layer = 0;
		float Facing = 1;
		uint16 CurrentAction = 0;
		int16 Animation = -1;
		int32 ExitMode = 0;
		bool CountsForVoice = false, UsesRecoveryAction = false, AnimationMarked = false;
		virtual void Turn(float NewFacing) = 0;
		virtual void RequestAction(uint8 Action) = 0;
		virtual std::array<float,2> SpeechFallback() const { return ActorDamageCentre(Motion.Position, DamageBounds); }
	};

	class ISceneDialogueStage : public ISceneBalloonSpeakers
	{
	public:
		FSceneInteraction Interaction;
		virtual std::optional<uint32> FindActor(std::string_view Name) = 0;
		virtual std::optional<uint32> Player() const = 0;
		virtual FSceneDialogueActor& Actor(uint32 Id) = 0;
		virtual FRefinedView StageView() const = 0;
		virtual float CameraZoom() const = 0;
		virtual const Simulation::FMatrix44& SpeechPixels() const = 0;
		virtual const Simulation::FMatrix44& InversePixels(uint32 ActorLayer) const = 0;
		PSYPHERCORE_API FSceneBalloonMetrics MeasureSpeaker(uint32 Id, Simulation::EMultiplyAdd Arithmetic);
		PSYPHERCORE_API std::optional<FBalloonActorSample> SampleSpeaker(std::string_view Name, bool WithBounds,
			Simulation::EMultiplyAdd Arithmetic) override;

	protected:
		~ISceneDialogueStage() = default;
	};

	struct FScenePageEntry
	{
		uint32 SceneId;
		uint16 PageIndex;
		EScenePageKind Kind;
		float Direction, OriginX;
		bool PositionActors, EnglishVoices;
		bool HasPlayerTrack = false, RequestPlayerExit = false;
		int32 DelayTicks = 0;
	};

	struct FSceneDialogueText
	{
		bool HasSheetName;
		std::span<const std::string> Messages;
		std::span<const FBalloonMessagePlacement> Layouts;
		FLettering Letters;
		FSceneBalloonStyle Style;
		EBalloonOffsets Offsets;
		Simulation::EMultiplyAdd Arithmetic;
		std::span<const std::array<uint8, 4>> Palette{};
		EShortSpeechLifetime ShortLines = EShortSpeechLifetime::UntilNextLine;
	};

	struct FSceneDialogueContinuation
	{
		FBalloonStack Stack{};
		bool RestartVoice = false;
	};

	/** Refined scene playback with its stage cast, shared speech tasks and voice player.
	 * The script or page, stage and text resources must outlive playback. */
	class PSYPHERCORE_API FSceneDialoguePage final : private IScenePageActors, private ISceneSwitchPages
	{
	public:
		FSceneDialoguePage(const FScenePage& Page, FSceneDialogueText Text, ISceneDialogueStage& Stage,
			FSceneBalloonTasks& Balloons, FRefinedSound& Sound, Simulation::FMersenneTwister& Random,
			FScenePageEntry Entry, FSceneDialogueContinuation Previous = {});
		FSceneDialoguePage(FScenePage&&, FSceneDialogueText, ISceneDialogueStage&, FSceneBalloonTasks&,
			FRefinedSound&, Simulation::FMersenneTwister&, FScenePageEntry, FSceneDialogueContinuation = {}) = delete;
		/** A resource-backed switch. Its script must outlive the task and all page changes. */
		FSceneDialoguePage(const FRefinedSceneResource& Resource, FSceneDialogueText Text, ISceneDialogueStage& Stage,
			FSceneBalloonTasks& Balloons, FRefinedSound& Sound, Simulation::FMersenneTwister& Random,
			FScenePageEntry Entry);
		FSceneDialoguePage(FRefinedSceneResource&&, FSceneDialogueText, ISceneDialogueStage&, FSceneBalloonTasks&,
			FRefinedSound&, Simulation::FMersenneTwister&, FScenePageEntry) = delete;
		void RequestSwitch();
		const FSceneSwitchCycle& SwitchCycle() const { return Cycle; }
		bool Playing() const override { return !Ended; }
		~FSceneDialoguePage();
		FSceneDialoguePage(const FSceneDialoguePage&) = delete;
		FSceneDialoguePage& operator=(const FSceneDialoguePage&) = delete;

		/** A logic pass of the scene task, including its entry delay and same-pass transitions. */
		bool UpdateTask(bool Suspended, bool SkipPressed, ESceneCueTiming Timing = ESceneCueTiming::CorrectOutOfOrder,
			bool CancelPressed = false);
		const FTaskSequence& TaskSequence() const { return Sequence; }
		/** A page update once the task is in its playing step. */
		bool Step(bool Suspended, bool SkipPressed, ESceneCueTiming Timing = ESceneCueTiming::CorrectOutOfOrder,
			bool CancelPressed = false);
		/** Release the cast. A switch phase may hand off its speech to the next page. */
		void End(bool KeepSpeech = false);
		uint32 Clock() const { return Playback.Clock; }
		EScenePageStop StopReason() const { return Playback.StopReason(); }
		FSceneDialogueContinuation Continuation() const { return {Stack, Playback.VoiceRestartPending()}; }
		void RewindWaitingPage();

	private:
		FSceneDialoguePage(FSceneDialogueText Text, ISceneDialogueStage& Stage, FSceneBalloonTasks& Balloons,
			FRefinedSound& Sound, Simulation::FMersenneTwister& Random, FScenePageEntry Entry);
		void Enter(const FScenePage& Data, bool RestartVoice);
		void StartPage(uint16 Index, bool PositionActors) override;
		void EndPage(bool KeepSpeech) override { End(KeepSpeech); }
		void RewindPage() override { RewindWaitingPage(); }
		bool FinishPagePass(EScenePageStop Reason, bool PastEnd, bool CancelPressed) override;
		bool PageVoicePreparing() const override;
		std::optional<uint32> FindActor(std::string_view Name) override;
		void SetDeferredAnimation(uint32 Actor, int16 Animation, bool KeepFrame) override;
		void ResumePageVoice() override;
		void CloseBalloonsAndStopVoice() override;
		void StepTrack(uint32 Actor, uint16 Index, const FSceneTrack& Track, FSceneTrackPlayback& State,
			const FSceneTrackTick& Tick) override;
		void Speak(uint32 Actor, const FSceneKey& Key, const FSceneTrackTick& Tick, const FSceneCommandContext& Context);
		void StartVoice(const FSceneVoiceCue& Cue, bool Restart);

		const FSceneScript* SwitchScript = nullptr;
		const FScenePage* Page = nullptr;
		FScenePagePlayback Playback;
		FSceneDialogueText Text;
		ISceneDialogueStage& Stage;
		FSceneBalloonTasks& Balloons;
		FRefinedSound& Sound;
		Simulation::FMersenneTwister& Random;
		FBalloonStack Stack;
		FScenePageEntry Entry;
		FSceneSwitchCycle Cycle;
		FTaskSequence Sequence;
		int32 StartDelay = 0;
		float VoiceX = 0;
		bool Ended = true;
	};
}
