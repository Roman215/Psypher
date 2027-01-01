#pragma once

#include "Presentation/Classic/ClassicDirector.h"
#include "Simulation/ScenePagePlayback.h"

namespace Psypher::Presentation
{
	/** A scene of the Classic game as it plays: the keys of its page given to the actors its tracks are named for. */
	class FClassicDrama final : public Simulation::IClassicStory, private IScenePageActors
	{
	public:
		/** The page, and the file of the words said in it. */
		PSYPHERCORE_API FClassicDrama(const FScenePage& InPage, std::string_view Words, Simulation::FClassicWorld& InWorld,
			Simulation::FClassicCamera& InCamera, FClassicDirector& InDirector, FClassicStage& InStage,
			Simulation::FClassicFade& InScreen, IClassicSceneHost& InHost);
		FClassicDrama(FScenePage&&, std::string_view, Simulation::FClassicWorld&, Simulation::FClassicCamera&, FClassicDirector&,
			FClassicStage&, Simulation::FClassicFade&, IClassicSceneHost&) = delete;

		/** Every actor takes its track's place, and the voice is readied; what was said before is put away. */
		PSYPHERCORE_API void Start();
		/** A step, after all has been drawn: what its keys ask is seen in the next. */
		PSYPHERCORE_API void Step();
		/** What is said in it goes with it, or is left to be heard and read to its end. */
		PSYPHERCORE_API void End(bool bLeavesSaid = false);
		/** At its end the one who is played stays in it, holding her mood. */
		void HoldHer() { bHoldsHer = true; }
		/** It is a chat of those who stand about in a home: heard from where they are, had again and again, and left by the button that
		 * cancels. */
		void BeChat() { bChat = true; }

		bool IsPlaying() const override { return bPlays; }
		Simulation::FClassicActor* TrackActor(int32 Track) const override;
		uint32 Clock() const { return Player.Clock; }
		const FScenePage& Page() const { return *Data; }

	private:
		using FClassicActor = Simulation::FClassicActor;

		std::optional<uint32> FindActor(std::string_view Name) override;
		void ResumePageVoice() override;
		void SetDeferredAnimation(uint32 Actor, int16 Animation, bool KeepFrame) override;
		void HideActor(uint32 Actor) override;
		void CloseBalloonsAndStopVoice() override;
		bool PassesOn() override { return !Host.ShowLineWhole(); }
		void StepTrack(uint32 Actor, uint16 Index, const FSceneTrack& Track, FSceneTrackPlayback& Playback,
			const FSceneTrackTick& Tick) override;

		FClassicActor& ActorOf(uint32 Index) const;
		Simulation::FClassicPlayer* Her() const;
		/** The voice of a chat is heard from between those who have it. */
		void PlaceVoice();
		void PlaceActor(FClassicActor& Actor, const FSceneTrack& Track, FSceneTrackPlayback& Playback);
		void Give(FClassicActor& Actor, const FSceneTrack& Track, uint16 Index, FSceneTrackPlayback& Playback);
		void Pose(FClassicActor& Actor, const FSceneKey& Key, FSceneTrackPlayback& Playback) const;
		void Move(FClassicActor& Actor, const FSceneKey& Key, uint16 Index, FSceneTrackPlayback& Playback) const;
		void Command(FClassicActor& Actor, const FSceneKey& Key, FSceneTrackPlayback& Playback) const;
		void MakeEffect(const FClassicActor& Actor, const FSceneKey& Key);
		void Advance(FClassicActor& Actor, const FSceneKey& Key, FSceneTrackPlayback& Playback) const;

		const FScenePage* Data;
		std::string Sheet;
		Simulation::FClassicWorld& World;
		Simulation::FClassicCamera& Camera;
		FClassicDirector& Director;
		FClassicStage& Stage;
		Simulation::FClassicFade& Screen;
		IClassicSceneHost& Host;
		FScenePagePlayback Player;
		/** The steps it waits before its first. */
		int32 Wait = 0;
		bool bPlays = false;
		bool bHoldsHer = false;
		bool bChat = false;
	};
}
