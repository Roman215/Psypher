#include "Simulation/ScenePagePlayback.h"

#include <algorithm>
#include <bit>

namespace Psypher
{
	namespace
	{
		void AdvanceTimers(IScenePageActors& Actors, uint32 Actor, FSceneTrackPlayback& State)
		{
			if (State.KeyTicks > 0) { --State.KeyTicks; }
			if (State.NextAnimationTicks > 0) { --State.NextAnimationTicks; }
			if (State.NextAnimationTicks == 0)
			{
				constexpr int16 NotFound = -2;
				if (State.NextAnimation >= 0)
				{
					Actors.SetDeferredAnimation(Actor, State.NextAnimation, State.KeepNextFrame);
				}
				else if (State.NextAnimation == NotFound) { Actors.HideActor(Actor); }
				State.NextAnimation = -1;
			}
		}
	}

	FScenePagePlayback::FScenePagePlayback(const FScenePage& Page, bool PendingVoiceRestart, bool bInLinesAlone)
		: Tracks(Page.Tracks.size()), Data(&Page), RestartVoice(PendingVoiceRestart), bLinesAlone(bInLinesAlone)
	{
		for (const auto& Track : Page.Tracks)
		{
			const bool Meril = !bLinesAlone && Page.Sound == 137 && Track.Actor == "meril";
			for (const auto& Key : Track.Keys)
			{
				if (Key.Start && (Key.Kind == ESceneKeyKind::Balloon || (Meril && Key.Kind == ESceneKeyKind::Command)))
				{
					SkipStops.push_back(Key.Start);
				}
			}
		}
		std::sort(SkipStops.begin(), SkipStops.end());
	}

	bool FScenePagePlayback::Step(IScenePageActors& Actors, FScenePageInput Input)
	{
		if (!Data || Stop != EScenePageStop::Playing) { return false; }
		if (Input.Suspended || Input.VoicePreparing) { return true; }
		if (PendingSkip)
		{
			const FSkip Scan = *PendingSkip;
			PendingSkip.reset();
			Skip(Actors, Scan);
			if (!PendingSkip) { Actors.FinishPagePass(Stop, Scan.PastEnd, Scan.Input.CancelPressed); }
			return Stop == EScenePageStop::Playing;
		}
		Advance(Actors, Input.Timing);
		const bool PastEnd = Stop == EScenePageStop::Exhausted;
		if (Stop != EScenePageStop::MissingActor)
		{
			while (NextStop < SkipStops.size() && SkipStops[NextStop] < Clock) { ++NextStop; }
			if (Input.SkipPressed && Actors.PassesOn())
			{
				if (NextStop == SkipStops.size()) { Stop = EScenePageStop::Skipped; }
				else { Skip(Actors, {Data, SkipStops[NextStop++], Input, PastEnd}); }
			}
		}
		if (!PendingSkip) { Actors.FinishPagePass(Stop, PastEnd, Input.CancelPressed); }
		return Stop == EScenePageStop::Playing;
	}

	void FScenePagePlayback::Rewind()
	{
		Clock = 0;
		Stop = EScenePageStop::Playing;
		ClearSkipStops();
		for (auto& Track : Tracks)
		{
			Track.NextKey = Track.KeyTicks = Track.NextAnimationTicks = 0;
			Track.LastKeyTick = 0;
			Track.NextAnimation = -1;
			Track.MoveKey.reset();
			Track.MovePhase = 0;
			Track.Motion.GoalSpeed = Track.Motion.Speed = {};
		}
	}

	void FScenePagePlayback::Advance(IScenePageActors& Actors, ESceneCueTiming Timing)
	{
		if (!Clock)
		{
			Actors.ResumePageVoice();
			NextStop = 0;
		}
		if (Clock >= Data->Length)
		{
			++Clock;
			Stop = EScenePageStop::Exhausted;
			return;
		}
		for (std::size_t I = 0; I < Data->Tracks.size(); ++I)
		{
			const auto& Track = Data->Tracks[I];
			const auto Actor = Actors.FindActor(Track.Actor);
			if (!Actor)
			{
				Stop = EScenePageStop::MissingActor;
				return;
			}
			auto& State = Tracks[I];
			FSceneTrackTick Tick{Clock, {}, false};
			AdvanceTimers(Actors, *Actor, State);
			if (State.NextKey < Track.Keys.size())
			{
				const auto& Key = Track.Keys[State.NextKey];
				const bool Retimed = Timing == ESceneCueTiming::CorrectOutOfOrder && State.NextKey > 0
					&& Key.Start < Track.Keys[State.NextKey - 1].Start && Clock == State.LastKeyTick + 1;
				if (Clock == Key.Start || Retimed)
				{
					Tick.Key = State.NextKey++;
					State.LastKeyTick = Clock;
					State.KeyTicks = std::bit_cast<int16>(Key.Length);
					if (RestartVoice && (Key.Kind == ESceneKeyKind::Balloon || Key.Kind == ESceneKeyKind::UncheckedBalloon))
					{
						Tick.RestartVoice = true;
						RestartVoice = false;
					}
				}
			}
			Actors.StepTrack(*Actor, static_cast<uint16>(I), Track, State, Tick);
		}
		++Clock;
	}

	void FScenePagePlayback::Skip(IScenePageActors& Actors, FSkip Scan)
	{
		// The scan keeps the authored tracks of the page where the button was pressed.
		// Later tracks use the live playback counters, even after a phase change.
		for (;;)
		{
			if (Scan.Advancing)
			{
				if (Actors.PageVoicePreparing())
				{
					PendingSkip = Scan;
					return;
				}
				const auto* PreviousPage = Data;
				Advance(Actors, Scan.Input.Timing);
				const bool PastEnd = Stop == EScenePageStop::Exhausted;
				if (!Actors.FinishPagePass(Stop, PastEnd, Scan.Input.CancelPressed)
					|| Stop != EScenePageStop::Playing) { return; }
				// A rewound waiting page shorter than the old destination cannot reach it.
				if (PastEnd && !Clock && Data == PreviousPage) { return; }
				Scan.Advancing = Clock < Scan.Destination;
				continue;
			}
			const std::size_t I = Scan.NextTrack++;
			if (I >= Scan.Source->Tracks.size() || I >= Tracks.size()) { return; }
			const auto& Track = Scan.Source->Tracks[I];
			const auto Actor = Actors.FindActor(Track.Actor);
			if (!Actor) { Stop = EScenePageStop::MissingActor; return; }
			AdvanceTimers(Actors, *Actor, Tracks[I]);
			for (std::size_t K = Tracks[I].NextKey; K < Track.Keys.size(); ++K)
			{
				const auto& Key = Track.Keys[K];
				if (Key.Start == Scan.Destination && (Key.Kind == ESceneKeyKind::Balloon || (!bLinesAlone && Key.Kind == ESceneKeyKind::Command)))
				{
					Actors.CloseBalloonsAndStopVoice();
					RestartVoice = Scan.Advancing = true;
				}
			}
		}
	}
}
