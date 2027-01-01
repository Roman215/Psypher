#include "Sound/Cri/AtomExLibrary.h"

#include "AtomCueLists.h"
#include "AtomExAisacs.h"
#include "Foundation/BigEndian.h"
#include "Sound/Cri/AtomCueCommands.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Cri
{
	using namespace CueLists;

	namespace
	{
		constexpr uint32 PlayItemBytes = 4;
		constexpr uint32 WaitBytes = 4;
		constexpr uint32 LoopEndBytes = 6;
		constexpr uint32 LoopMarkBytes = 4;
		constexpr uint16 ComboCode = 94;
		constexpr uint16 FirstTrack = 0xFFFF;
		/** A draw by chance is over 0 to 100, the weights being percentages. */
		constexpr int32 Percent = 100;

		bool KindCarried(uint8 Type)
		{
			switch (static_cast<ESequenceKind>(Type))
			{
			case ESequenceKind::Every:
			case ESequenceKind::Weighted:
			case ESequenceKind::WithoutRepeat:
			case ESequenceKind::Combo:
				return true;
			}
			return false;
		}

		/** Whether every event of a track's list is one this port carries, each play's synth with it (its wave one the
		 * loaded sheet can play). */
		bool EventsCarried(const FAtomExCueSheet& Loaded, std::span<const uint8> Events)
		{
			const FCueSheet& Sheet = Loaded.Sheet();
			std::size_t At = 0;
			while (At + 3 <= Events.size())
			{
				const uint16 Code = BigEndian::ReadU16(Events, At);
				const std::size_t Size = Events[At + 2];
				if (At + 3 + Size > Events.size())
				{
					return false;
				}
				const std::span<const uint8> Bytes = Events.subspan(At + 3, Size);
				At += 3 + Size;
				switch (Code)
				{
				case EndOfList:
				case EndTrack:
					break;
				case PlayItem:
				{
					if (Size < PlayItemBytes || static_cast<ECueItem>(BigEndian::ReadU16(Bytes, 0)) != ECueItem::Synth)
					{
						return false;
					}
					const uint16 Synth = BigEndian::ReadU16(Bytes, 2);
					const FWaveform* Waveform = WaveformOf(Sheet, Synth);
					if (!Waveform || !Loaded.CanPlay(*Waveform) || !Sheet.Synths()[Synth].LocalAisacs.empty()
						|| !CueCommandsCarried(ListOf(Sheet, Sheet.Synths()[Synth].Command), EAtomCueSource::Synth))
					{
						return false;
					}
					break;
				}
				case Wait:
					if (Size < WaitBytes)
					{
						return false;
					}
					break;
				case LoopEnd:
					if (Size < LoopEndBytes)
					{
						return false;
					}
					break;
				case LoopMark:
					if (Size < LoopMarkBytes)
					{
						return false;
					}
					break;
				default:
					return false;
				}
			}
			return true;
		}

		/** Whether a start time can seek through every track of the sequence: their events plays and waits alone. */
		bool SeekCarried(const FCueSheet& Sheet, const FCueSequence& Sequence)
		{
			for (const uint16 Track : Sequence.Tracks)
			{
				const std::span<const uint8> Events = ListOf(Sheet, Sheet.Tracks()[Track].Event);
				for (std::size_t At = 0; At + 3 <= Events.size(); At += 3 + Events[At + 2])
				{
					const uint16 Code = BigEndian::ReadU16(Events, At);
					if (Code != EndOfList && Code != PlayItem && Code != Wait)
					{
						return false;
					}
				}
			}
			return true;
		}

		/** The draw a start of a sequence choosing by chance makes (none for the others): over 0 to 100, or to the
		 * weights' sum but the last chosen's, or to the tracks' count less one where the sequence has no weights. */
		uint16 DrawTrack(ESequenceKind Kind, uint16 Count, int16 Last, std::span<const uint16> Weights,
			FAtomRandom& Random)
		{
			int32 Greatest = Percent;
			switch (Kind)
			{
			case ESequenceKind::Weighted:
				if (Weights.empty())
				{
					Greatest = Count - 1;
				}
				break;
			case ESequenceKind::WithoutRepeat:
				if (Last >= 0 && Weights.empty())
				{
					Greatest = Count - 1;
				}
				else if (Last >= 0)
				{
					uint16 Sum = 0;
					for (uint16 Track = 0; Track < Count; ++Track)
					{
						if (Track != Last)
						{
							Sum = static_cast<uint16>(Sum + Weights[Track]);
						}
					}
					Greatest = Sum;
				}
				break;
			default:
				return 0;
			}
			return static_cast<uint16>(Random.Draw(0, Greatest));
		}

		/** A source's time control set to Time, where it has a time AISAC; whether it changed. */
		bool SetTime(FAtomExParameters& Source, const std::optional<uint16>& TimeAisac, int32 Time)
		{
			return TimeAisac && Source.SetControl(static_cast<uint16>(Aisacs::TimeControlBase + *TimeAisac),
				static_cast<float>(Time));
		}

		/** A combo's track after Last: the next, past the last its loop's (or the first), and the first again when its
		 * time has passed since the last start. */
		int16 NextComboTrack(int16 Last, uint16 Count, const FAtomCueCombo& Combo, uint64 Now, uint64 LastStart)
		{
			int16 Next = static_cast<int16>(Last + 1);
			if (Count <= Next)
			{
				Next = Combo.LoopBackTrack == FirstTrack ? int16{0} : static_cast<int16>(Combo.LoopBackTrack);
			}
			if (Now - LastStart > static_cast<uint64>(Combo.Milliseconds) * 1000)
			{
				Next = 0;
			}
			return Next;
		}
	}

	bool FAtomExLibrary::CueCarried(const FAtomExCueSheet& Loaded, const FCueSequence& Sequence) const
	{
		const FCueSheet& Sheet = Loaded.Sheet();
		const std::span<const uint8> Commands = ListOf(Sheet, Sequence.Command);
		const bool bChooses = static_cast<ESequenceKind>(Sequence.Type) != ESequenceKind::Every;
		if (!KindCarried(Sequence.Type) || !Aisacs::Carried(Sheet, Sequence.LocalAisacs)
			|| Sequence.Tracks.size() > MostTracks
			|| (bChooses && Sequence.Tracks.empty())
			|| (static_cast<ESequenceKind>(Sequence.Type) == ESequenceKind::Combo && !ListHolds(Commands, ComboCode))
			|| !CueCommandsCarried(Commands, EAtomCueSource::Sequence))
		{
			return false;
		}
		for (const uint16 Track : Sequence.Tracks)
		{
			if (Track >= Sheet.Tracks().size())
			{
				return false;
			}
			const FCueTrack& Played = Sheet.Tracks()[Track];
			const std::span<const uint8> Settings = ListOf(Sheet, Played.Command);
			if (!Aisacs::Carried(Sheet, Played.LocalAisacs)
				|| !CueCommandsCarried(Settings, bChooses ? EAtomCueSource::ChosenTrack : EAtomCueSource::Track))
			{
				return false;
			}
			// The events of a track that never plays are never read.
			if (!CueCommandsNeverPlay(Settings) && !EventsCarried(Loaded, ListOf(Sheet, Played.Event)))
			{
				return false;
			}
		}
		return true;
	}

	uint32 FAtomExLibrary::Start(FAtomExPlayer& Player)
	{
		Player.bStarted = true;
		Player.StopCalls = 2;
		if (!Player.Sheet || Playbacks.size() >= MostPlaybacks)
		{
			return 0;
		}
		FAtomExCueSheet& Loaded = *Player.Sheet;
		const FCueSheet& Sheet = Loaded.Sheet();
		const FCue* Cue = Sheet.FindCue(Player.Cue);
		if (!Cue || Cue->Reference != ECueItem::Sequence || Cue->ReferenceIndex >= Sheet.Sequences().size()
			|| !CueCarried(Loaded, Sheet.Sequences()[Cue->ReferenceIndex]))
		{
			return 0;
		}
		const FCueSequence& Sequence = Sheet.Sequences()[Cue->ReferenceIndex];
		if (Player.StartTime > 0 && !SeekCarried(Sheet, Sequence))
		{
			return 0;
		}

		FPlayback Playback;
		Playback.Id = NextPlayback++;
		Playback.Player = &Player;
		Playback.Sheet = &Loaded;
		Playback.Sequence = &Sequence;
		Playback.TimeAisac = Aisacs::TimeAisac(Sheet, Sequence.LocalAisacs);
		Playback.Own = Player.Parameters;
		Playback.Paused = Player.bPaused ? PausedByPlayer : 0;
		Playback.Time = static_cast<int32>(Player.StartTime);
		FAtomCueSettings Settings;
		if (!ApplyCueCommands(ListOf(Sheet, Sequence.Command), Sheet.StringValues(), Buses, Player.Random[0],
			Playback.SequenceParameters, Settings))
		{
			return 0;
		}
		Playback.Category = Settings.Category;
		// The cue's limit counts the playback; reached, its oldest playback is stopped at once and gives up its place.
		if (Settings.CueLimit)
		{
			if (const std::optional<uint32> Oldest = Loaded.ClaimCueLimit(*Settings.CueLimit, Playback.Id))
			{
				StopPlaybackById(*Oldest);
			}
		}
		// A combo's command keeps the time of this start in the sheet, giving the last start's to the choice.
		uint64 LastStart = 0;
		if (Settings.Combo)
		{
			LastStart = Loaded.ExchangeComboStart(Sequence.Command, Settings.Combo->StoredStart, LastServe);
		}
		for (const uint16 Track : ChooseTracks(Loaded, Cue->ReferenceIndex, Settings.Combo, LastStart,
			Player.Random[0]))
		{
			FTrackPlay Play;
			Play.Track = &Sheet.Tracks()[Track];
			Play.TimeAisac = Aisacs::TimeAisac(Sheet, Play.Track->LocalAisacs);
			// A start time is where the track's first reading begins.
			Play.Remaining = static_cast<int32>(Player.StartTime);
			Play.bSeeking = Player.StartTime > 0;
			FAtomCueSettings TrackSettings;
			if (!ApplyCueCommands(ListOf(Sheet, Play.Track->Command), Sheet.StringValues(), Buses, Player.Random[0],
				Play.Parameters, TrackSettings))
			{
				Loaded.ReleaseCueLimit(Playback.Id);
				return 0;
			}
			// A track whose chance to play was missed is let go; the start goes on with the next.
			if (TrackSettings.bPlays)
			{
				Playback.Tracks[Playback.TrackCount++] = std::move(Play);
			}
		}
		Playbacks.push_back(Playback);
		Player.OwnStatus = EAtomExPlayerStatus::Preparing;
		Player.LastStarted = Playback.Id;
		Player.LastTime = 0;
		// Under a fader the playback is held until its fade in begins; the fader pauses with the player.
		if (Player.Fader)
		{
			FPlayback& Started = Playbacks.back();
			Started.Paused |= HeldByFader;
			Started.bFaded = true;
			Player.Fader->bPaused = Player.bPaused;
			FadeIn(*Player.Fader, Started.Id);
		}
		return Playback.Id;
	}

	void FAtomExLibrary::Stop(FAtomExPlayer& Player)
	{
		Player.bStarted = false;
		// What its fader fades is left to the fader, whose fade out stops it.
		for (FPlayback& Playback : Playbacks)
		{
			if (Playback.Player == &Player && !Playback.bEnded && !Playback.bFaded)
			{
				StopPlayback(Playback);
			}
		}
		if (Player.Fader)
		{
			FadeOut(*Player.Fader);
			for (FPlayback& Playback : Playbacks)
			{
				if (Playback.Player == &Player && !Playback.bEnded)
				{
					EndReading(Playback);
				}
			}
		}
		if (Player.OwnStatus == EAtomExPlayerStatus::PlayEnded)
		{
			Player.OwnStatus = EAtomExPlayerStatus::Stopped;
		}
	}

	void FAtomExLibrary::StopPlayback(FPlayback& Playback)
	{
		Playback.bStopped = true;
		for (uint32 Index = 0; Index < Playback.TrackCount; ++Index)
		{
			Playback.Tracks[Index].bRead = true;
			Playback.Tracks[Index].Loops.clear();
			StopTrack(Playback, Index);
		}
	}

	void FAtomExLibrary::EndReading(FPlayback& Playback)
	{
		for (uint32 Index = 0; Index < Playback.TrackCount; ++Index)
		{
			Playback.Tracks[Index].bRead = true;
			Playback.Tracks[Index].Loops.clear();
		}
	}

	std::vector<uint16> FAtomExLibrary::ChooseTracks(FAtomExCueSheet& Loaded, uint16 Index,
		const std::optional<FAtomCueCombo>& Combo, uint64 LastStart, FAtomRandom& Generator) const
	{
		const FCueSequence& Sequence = Loaded.Sheet().Sequences()[Index];
		const ESequenceKind Kind = static_cast<ESequenceKind>(Sequence.Type);
		if (Kind == ESequenceKind::Every)
		{
			return Sequence.Tracks;
		}
		const std::span<const uint16> Weights = Sequence.TrackWeights;
		const uint16 Count = static_cast<uint16>(Sequence.Tracks.size());
		int16 Last = Loaded.LastTrack(Index);
		const uint16 Draw = DrawTrack(Kind, Count, Last, Weights, Generator);
		if (Kind == ESequenceKind::Combo)
		{
			Last = NextComboTrack(Last, Count, *Combo, LastServe, LastStart);
		}
		uint16 Sum = 0;
		for (uint16 Track = 0; Track < Count; ++Track)
		{
			switch (Kind)
			{
			case ESequenceKind::Weighted:
				Sum = static_cast<uint16>(Sum + (Weights.empty() ? Percent / Count : Weights[Track]));
				if (Sum >= Draw)
				{
					return {Sequence.Tracks[Track]};
				}
				break;
			case ESequenceKind::WithoutRepeat:
				if (Track == Last)
				{
					break;
				}
				Sum = static_cast<uint16>(Sum + (Weights.empty() ? 1 : Weights[Track]));
				if (Draw <= Sum)
				{
					// The sheet remembers the choice only where there is another to make.
					if (Count > 1)
					{
						Loaded.SetLastTrack(Index, static_cast<int16>(Track));
					}
					return {Sequence.Tracks[Track]};
				}
				break;
			default:
				if (Track == Last)
				{
					Loaded.SetLastTrack(Index, Last);
					return {Sequence.Tracks[Track]};
				}
				break;
			}
		}
		return {};
	}

	void FAtomExLibrary::ServePlaybacks(uint64 Now)
	{
		for (FPlayback& Playback : Playbacks)
		{
			if (Playback.bEnded)
			{
				continue;
			}
			if (!Playback.bServed)
			{
				Playback.bServed = true;
				Playback.Last = LastServe;
			}
			// A stopped or paused playback's clock does not run, nor set its sequence's time control.
			const bool bClockRuns = !Playback.bStopped && Playback.Paused == 0;
			double Whole = 0.0;
			if (bClockRuns)
			{
				Playback.Fraction = std::modf(static_cast<double>(Now - Playback.Last) * static_cast<double>(1.0f)
					/ 1000.0 + Playback.Fraction, &Whole);
			}
			const int32 Milliseconds = static_cast<int32>(Whole);
			Playback.Last = Now;
			Playback.VoiceControl = 0;
			// The sequence's control is its time before this serving; each track's, every serving whether it still
			// reads or not, the sequence's time and the serving's milliseconds, less the loops it returns through.
			Playback.bTimeChanged = bClockRuns && SetTime(Playback.SequenceParameters, Playback.TimeAisac, Playback.Time);
			for (uint32 Index = 0; Index < Playback.TrackCount; ++Index)
			{
				FTrackPlay& Track = Playback.Tracks[Index];
				Track.Elapsed = Milliseconds;
				Track.bTimeChanged = SetTime(Track.Parameters, Track.TimeAisac, Playback.Time + Milliseconds);
				if (!Track.bRead)
				{
					Track.Remaining += Milliseconds;
					ReadEvents(Playback, Index);
				}
			}
			// The sequence's time follows its first track's.
			const int32 Elapsed = Playback.TrackCount > 0 ? Playback.Tracks[0].Elapsed : Milliseconds;
			Playback.Time += Elapsed;
			if (Elapsed < 0)
			{
				Playback.bTimeChanged |= SetTime(Playback.SequenceParameters, Playback.TimeAisac, Playback.Time);
			}
			// The sequence is done at the end of the serving that finds its tracks read and holding no sound or loop.
			bool bDone = Playback.Sounds == 0;
			for (uint32 Index = 0; Index < Playback.TrackCount; ++Index)
			{
				bDone = bDone && Playback.Tracks[Index].bRead && Playback.Tracks[Index].Loops.empty();
			}
			Playback.bEnded = bDone;
		}
		LastServe = Now;
	}

	void FAtomExLibrary::ReadEvents(FPlayback& Playback, uint32 TrackIndex)
	{
		FTrackPlay& Track = Playback.Tracks[TrackIndex];
		const std::span<const uint8> Events = ListOf(Playback.Sheet->Sheet(), Track.Track->Event);
		while (!Track.bRead && Track.Remaining >= 0)
		{
			if (Track.Position + 3 > Events.size())
			{
				PlayHeld(Playback, TrackIndex, Track.Remaining);
				Track.bRead = true;
				break;
			}
			const std::size_t Record = Track.Position;
			const uint16 Code = BigEndian::ReadU16(Events, Record);
			const std::span<const uint8> Bytes = Events.subspan(Record + 3, Events[Record + 2]);
			Track.Position += 3 + Bytes.size();
			switch (Code)
			{
			case PlayItem:
				// Seeking, a play waits to see whether the time passes the wait after it.
				if (Track.bSeeking)
				{
					Track.Held.push_back(BigEndian::ReadU16(Bytes, 2));
				}
				else
				{
					PlaySynth(Playback, TrackIndex, BigEndian::ReadU16(Bytes, 2), 0);
				}
				break;
			case Wait:
			{
				const auto Length = static_cast<int32>(BigEndian::ReadU32(Bytes, 0));
				if (Track.bSeeking && Track.Remaining - Length >= 0)
				{
					Track.Held.clear();
				}
				else
				{
					PlayHeld(Playback, TrackIndex, Track.Remaining);
				}
				Track.Remaining -= Length;
				break;
			}
			case EndOfList:
				PlayHeld(Playback, TrackIndex, Track.Remaining);
				Track.bRead = true;
				break;
			case LoopMark:
				for (std::size_t At = 0; At + LoopMarkBytes <= Bytes.size(); At += LoopMarkBytes)
				{
					const uint16 Number = BigEndian::ReadU16(Bytes, At);
					const uint16 Count = BigEndian::ReadU16(Bytes, At + 2);
					const bool bKnown = std::any_of(Track.Loops.begin(), Track.Loops.end(),
						[Number](const FLoop& Loop) { return Loop.Number == Number; });
					// The mark is the record itself, read again (and passed over) on each return.
					if (Count != 0 && !bKnown)
					{
						Track.Loops.push_back({Number, Count, Record});
					}
				}
				break;
			case LoopEnd:
			{
				const uint16 Number = BigEndian::ReadU16(Bytes, 0);
				const auto Loop = std::find_if(Track.Loops.begin(), Track.Loops.end(),
					[Number](const FLoop& Each) { return Each.Number == Number; });
				if (Loop == Track.Loops.end())
				{
					break;
				}
				if (Loop->Count == 0)
				{
					Track.Loops.erase(Loop);
					break;
				}
				Track.Position = Loop->Mark;
				--Loop->Count;
				// The track's own time is not moved back (the loop's waits take it again); its control is.
				Track.Elapsed -= static_cast<int32>(BigEndian::ReadU32(Bytes, 2));
				Track.bTimeChanged |= SetTime(Track.Parameters, Track.TimeAisac, Playback.Time + Track.Elapsed);
				break;
			}
			case EndTrack:
				StopTrack(Playback, TrackIndex);
				Track.Loops.clear();
				Track.bRead = true;
				break;
			default:
				Track.bRead = true;
				break;
			}
		}
	}

	void FAtomExLibrary::PlayHeld(FPlayback& Playback, uint32 TrackIndex, int32 Milliseconds)
	{
		FTrackPlay& Track = Playback.Tracks[TrackIndex];
		Track.bSeeking = false;
		const std::vector<uint16> Held = std::move(Track.Held);
		Track.Held.clear();
		for (const uint16 Synth : Held)
		{
			PlaySynth(Playback, TrackIndex, Synth, Milliseconds);
		}
	}

	void FAtomExLibrary::StopTrack(const FPlayback& Playback, uint32 TrackIndex)
	{
		for (FSound& Sound : Sounds)
		{
			if (Sound.Playback == Playback.Id && Sound.Track == TrackIndex && !Sound.bLost)
			{
				Sound.bStopping = true;
			}
		}
	}
}
