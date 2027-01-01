#pragma once

#include "Simulation/RefinedScene.h"

namespace Psypher
{
	enum class ESceneCueTiming { CorrectOutOfOrder, Authored };
	enum class EScenePageStop { Playing, Exhausted, Skipped, MissingActor };

	struct FSceneTrackTick
	{
		uint32 Clock;
		std::optional<uint16> Key;
		bool RestartVoice = false;
	};

	class IScenePageActors
	{
	public:
		virtual std::optional<uint32> FindActor(std::string_view Name) = 0;
		virtual void ResumePageVoice() = 0;
		virtual void SetDeferredAnimation(uint32 Actor, int16 Animation, bool KeepFrame) = 0;
		/** An animation named for a key's end is not among the actor's: the Classic mode hides it. */
		virtual void HideActor(uint32 /*Actor*/) {}
		virtual void CloseBalloonsAndStopVoice() = 0;
		/** Asked as the button is pressed, this step's keys given: false when that only shows the words whole. */
		virtual bool PassesOn() { return true; }
		/** A switch can select a new page before the next internal fast-forward tick. */
		virtual bool FinishPagePass(EScenePageStop, bool /*PastEnd*/, bool /*CancelPressed*/) { return true; }
		virtual bool PageVoicePreparing() const { return false; }
		virtual void StepTrack(uint32 Actor, uint16 Index, const FSceneTrack& Data,
			FSceneTrackPlayback& Playback, const FSceneTrackTick& Tick) = 0;

	protected:
		~IScenePageActors() = default;
	};

	struct FScenePageInput
	{
		bool Suspended = false, VoicePreparing = false, SkipPressed = false;
		ESceneCueTiming Timing = ESceneCueTiming::CorrectOutOfOrder;
		bool CancelPressed = false;
	};

	/** One pass through a scene's page. The scene owner handles looping and scene completion. */
	class PSYPHERCORE_API FScenePagePlayback
	{
	public:
		FScenePagePlayback() = default;
		/** `bLinesAlone`: a press goes on to the next line said, as the Classic mode has it, never to a command beside one. */
		explicit FScenePagePlayback(const FScenePage& Page, bool PendingVoiceRestart = false, bool bInLinesAlone = false);
		FScenePagePlayback(FScenePage&&, bool = false, bool = false) = delete;
		std::span<FSceneTrackPlayback> TrackStates() { return Tracks; }
		std::span<const FSceneTrackPlayback> TrackStates() const { return Tracks; }
		uint32 Clock = 0;

		/** False at the end of the page or when a track has no actor. The page must live throughout playback. */
		bool Step(IScenePageActors& Actors, FScenePageInput Input = {});
		EScenePageStop StopReason() const { return Stop; }
		bool VoiceRestartPending() const { return RestartVoice; }
		/** Loop a waiting switch page in place, retaining its actor binding, layout and approach target. */
		void Rewind();
		std::size_t RemainingSkipStops() const { return SkipStops.size() - NextStop; }
		void ClearSkipStops() { NextStop = SkipStops.size(); }
		bool WaitingDuringSkip() const { return PendingSkip.has_value(); }

	private:
		std::vector<FSceneTrackPlayback> Tracks;
		const FScenePage* Data = nullptr;
		EScenePageStop Stop = EScenePageStop::Playing;
		std::vector<uint16> SkipStops;
		std::size_t NextStop = 0;
		bool RestartVoice = false, bLinesAlone = false;
		void Advance(IScenePageActors& Actors, ESceneCueTiming Timing);
		struct FSkip
		{
			const FScenePage* Source;
			uint16 Destination;
			FScenePageInput Input;
			bool PastEnd;
			std::size_t NextTrack = 0;
			bool Advancing = false;
		};
		std::optional<FSkip> PendingSkip;
		void Skip(IScenePageActors& Actors, FSkip Scan);
	};
}
