#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/Sprite.h"

#include <algorithm>
#include <bit>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr int32 Thousand = 1000;
		constexpr uint32 SetClears = SpriteFlags::NotPlayable | SpriteFlags::Marked | SpriteFlags::MarkedThisStep;
		constexpr uint32 StepClears = SpriteFlags::Shown | SpriteFlags::MarkedThisStep | SpriteFlags::KeyEnded;

		/** The keyframe at a place in the set's table, or none past it (the game's own data never reaches there). */
		const FSpriteKey* KeyAt(const FSpriteAnimationSet& Set, int64 Place)
		{
			return Place >= 0 && Place < static_cast<int64>(Set.Keys.size()) ? &Set.Keys[static_cast<std::size_t>(Place)] : nullptr;
		}

		void Raise(ISpriteEvents* Events, const FSpriteKey& Key)
		{
			if (Events != nullptr)
			{
				Events->OnSpriteEvent(Key.Event);
			}
		}

		/**
		 * The time along a sequence's path to a keyframe, as the game counts it: from keyframe 0, the start keyframe's
		 * predecessors skipped, each keyframe's length added and the path followed to the next or the jump, until the
		 * target or a jump back. The jumps are taken as places in the sequence, not counted from the start keyframe as
		 * the track takes them, so where a sequence starts past keyframe 0 the time can differ from the track's own.
		 */
		int32 PathTime(const FSpriteAnimationSet& Set, const FSpriteSequence& Sequence, int32 Start, int32 Target)
		{
			int32 Time = 0;
			int32 Place = 0;
			while (Place < Target)
			{
				if (Place < Start)
				{
					++Place;
					continue;
				}
				const FSpriteKey* Key = KeyAt(Set, static_cast<int64>(Sequence.FirstKey) + Place);
				if (Key == nullptr)
				{
					break;
				}
				Time += Key->Duration;
				if ((Key->Flags & SpriteKeyFlags::Jump) == 0)
				{
					++Place;
				}
				else
				{
					if (Key->Jump <= Place)
					{
						break;
					}
					Place = Key->Jump;
				}
			}
			return Time;
		}

		void StartTrack(FSprite& Sprite, FSpriteTrack& Track, uint16 SequenceIndex, ISpriteEvents* Events)
		{
			const FSpriteSequence& Sequence = Sprite.Set->Sequences[SequenceIndex];
			Track.Sequence = SequenceIndex;
			Track.Start = Sequence.Start;
			Track.Key = 0;
			Track.LayerOffset = 0;
			Track.DisplayList = 0;
			Track.Priority = 0;
			Track.Depth = 0;
			Track.FrameBounds = {};
			Track.Bounds = {};
			Track.TimeStep = -1;
			Track.TimeDuration = -1;
			Track.TimeRemaining = -1;
			Track.Time = -1.0f;

			uint16 Flags = SpriteTrackFlags::Entered;
			Track.Flags = 0;
			if (Sequence.Keys <= Sequence.Start)
			{
				Flags |= SpriteTrackFlags::Stopped;
				Track.Flags = SpriteTrackFlags::Stopped;
			}
			// An empty track still reads its start keyframe, which is the next sequence's.
			const FSpriteKey* Key = KeyAt(*Sprite.Set, static_cast<int64>(Sequence.FirstKey) + Sequence.Start);
			Track.Duration = Key != nullptr ? Key->Duration : 0;
			Track.Remaining = Track.Duration * Thousand;
			if ((Sprite.Flags & SpriteFlags::EventsAtSet) == 0)
			{
				Track.Flags = Flags;
			}
			else if (Key != nullptr && (Key->Flags & SpriteKeyFlags::RaisesEvent) != 0)
			{
				Raise(Events, *Key);
			}
		}

		void AdvanceTrack(FSprite& Sprite, FSpriteTrack& Track, int32 Elapsed, ISpriteEvents* Events)
		{
			const FSpriteAnimationSet& Set = *Sprite.Set;
			const FSpriteSequence& Sequence = Set.Sequences[Track.Sequence];
			const int64 First = Sequence.FirstKey;
			if ((Track.Flags & SpriteTrackFlags::Turned) != 0)
			{
				Track.Flags &= static_cast<uint16>(~SpriteTrackFlags::Turned);
			}
			while ((Track.Flags & (SpriteTrackFlags::Stopped | SpriteTrackFlags::Held | SpriteTrackFlags::Paused)) == 0)
			{
				const int64 Place = First + Track.Start + Track.Key;
				const FSpriteKey* Key = KeyAt(Set, Place);
				if (Key == nullptr)
				{
					Track.Flags |= SpriteTrackFlags::Stopped | SpriteTrackFlags::Turned;
					return;
				}
				if ((Track.Flags & SpriteTrackFlags::Entered) != 0)
				{
					Track.Flags &= static_cast<uint16>(~SpriteTrackFlags::Entered);
					if ((Key->Flags & SpriteKeyFlags::RaisesEvent) != 0)
					{
						Raise(Events, *Key);
					}
				}
				const int32 Before = Track.Remaining;
				Track.Remaining = Before - Elapsed;
				Elapsed -= Before;
				if (Track.Remaining < 1)
				{
					if ((Key->Flags & SpriteKeyFlags::StopAllTracks) != 0)
					{
						for (FSpriteTrack& Other : Sprite.Tracks)
						{
							Other.Flags |= SpriteTrackFlags::Stopped | SpriteTrackFlags::Turned;
						}
					}
					else if ((Key->Flags & SpriteKeyFlags::Jump) != 0)
					{
						const int16 From = Track.Key;
						Track.Key = static_cast<int16>(Key->Jump);
						uint16 Flags = Track.Flags | SpriteTrackFlags::JumpedForward;
						if (static_cast<int32>(Key->Jump) <= From)
						{
							Flags = Track.Flags & static_cast<uint16>(~SpriteTrackFlags::JumpedForward);
						}
						const int32 Target = static_cast<int32>(static_cast<int16>(Key->Jump)) + Track.Start;
						const FSpriteKey* Next = Target < Sequence.Keys ? KeyAt(Set, First + Target) : nullptr;
						if (Next != nullptr)
						{
							Sprite.LoopTime = static_cast<float>(PathTime(Set, Sequence, Track.Start, Target));
							Track.Duration = Next->Duration;
							Track.Remaining = Track.Duration * Thousand;
							Track.Flags = Flags | SpriteTrackFlags::Turned;
						}
						else
						{
							Track.Flags = Flags | SpriteTrackFlags::Turned | SpriteTrackFlags::Stopped;
						}
					}
					else if ((Key->Flags & SpriteKeyFlags::Stop) != 0)
					{
						Track.Flags |= SpriteTrackFlags::Turned | SpriteTrackFlags::Stopped;
					}
					else if ((Key->Flags & SpriteKeyFlags::Hold) != 0)
					{
						Track.Flags |= SpriteTrackFlags::Turned | SpriteTrackFlags::Held;
					}
					else
					{
						++Track.Key;
						const FSpriteKey* Next = KeyAt(Set, First + Track.Start + Track.Key);
						Track.Duration = Next != nullptr ? Next->Duration : 0;
						Track.Remaining = Track.Duration * Thousand;
					}
					Sprite.Flags |= SpriteFlags::KeyEnded;
					const uint16 After = Track.Flags;
					Track.Flags = After | SpriteTrackFlags::Entered;
					if ((Key->Flags & SpriteKeyFlags::MarksSprite) != 0)
					{
						Sprite.Flags |= SpriteFlags::Marked | SpriteFlags::MarkedThisStep;
					}
					if ((After & SpriteTrackFlags::Turned) != 0)
					{
						Track.Flags |= SpriteTrackFlags::HasTurned;
					}
				}
				if (Elapsed < 1)
				{
					return;
				}
			}
		}

		void FadeColours(FSprite& Sprite)
		{
			for (std::size_t Index = 0; Index < Sprite.Colours.size(); ++Index)
			{
				const int32 Steps = Sprite.ColourFades[Index];
				if (Steps <= 0)
				{
					continue;
				}
				FSpriteColour& Colour = Sprite.Colours[Index];
				const FSpriteColour& Target = Sprite.ColourTargets[Index];
				const auto Fade = [Steps](uint8 From, uint8 To) { return static_cast<uint8>(From + (To - From) / Steps); };
				Colour = FSpriteColour{Fade(Colour.R, Target.R), Fade(Colour.G, Target.G), Fade(Colour.B, Target.B),
					Fade(Colour.A, Target.A)};
				Sprite.ColourFades[Index] = static_cast<int16>(Steps - 1);
			}
		}

		bool MainTrackEnded(const FSprite& Sprite, const FSpriteAnimation& Animation)
		{
			return Animation.MainTrack < Sprite.Tracks.size()
				&& (Sprite.Tracks[Animation.MainTrack].Flags & (SpriteTrackFlags::Stopped | SpriteTrackFlags::Held)) != 0;
		}
	}

	bool FSprite::SetAnimation(int32 Index, float StartTime, ISpriteEvents* Events)
	{
		if (Set == nullptr)
		{
			return false;
		}
		if (Index >= static_cast<int32>(Set->Animations.size()))
		{
			PreviousAnimation = Animation;
			Animation = -1;
			return false;
		}
		if (Index < 0)
		{
			PreviousAnimation = Animation;
			Animation = -1;
			Tracks.clear();
			Boxes.clear();
			return false;
		}
		const FSpriteAnimation& Chosen = Set->Animations[static_cast<std::size_t>(Index)];
		if ((Chosen.Flags & 1) != 0)
		{
			Flags |= SpriteFlags::NotPlayable;
			Animation = -1;
			return false;
		}
		PreviousAnimation = Animation;
		Animation = static_cast<int16>(Index);
		LoopTime = Time = TimeUnlooped = TimeSinceSet = 0.0f;
		Flags = (Flags & ~SetClears) | SpriteFlags::KeyEnded;
		if (Chosen.Tracks == 0)
		{
			Tracks.clear();
			Boxes.clear();
			Animation = -1;
			return false;
		}
		if (Tracks.size() != Chosen.Tracks)
		{
			// New tracks start from the identity and black, opaque colours; tracks of the same count are kept as they are.
			Tracks.assign(Chosen.Tracks, FSpriteTrack{});
			for (std::size_t Track = 0; Track < Tracks.size(); ++Track)
			{
				Tracks[Track].Index = static_cast<uint16>(Track);
			}
			Boxes.clear();
		}
		if (Boxes.empty())
		{
			Boxes.assign(static_cast<std::size_t>(Set->MostBoxes) * Tracks.size(), FSpriteBoxResult{});
			BoxesUsed = 0;
		}

		Flags |= SpriteFlags::Starting;
		for (std::size_t Track = 0; Track < Chosen.Tracks; ++Track)
		{
			StartTrack(*this, Tracks[Track], static_cast<uint16>(Chosen.FirstSequence + Track), Events);
		}
		Flags &= ~SpriteFlags::Starting;

		if (StartTime > 0.0f)
		{
			const int32 Kept = Speed;
			Speed = std::max(0, TruncateToInt32(StartTime * 1000.0f));
			Step(Events);
			Speed = std::max(0, Kept);
		}
		return true;
	}

	int32 FSprite::MainSequenceDuration() const
	{
		return SequenceDuration(Animation);
	}

	int32 FSprite::SequenceDuration(int32 Index) const
	{
		if (!Set || Index < 0 || static_cast<std::size_t>(Index) >= Set->Animations.size()) { return 0; }
		const auto& Current = Set->Animations[Index];
		const std::size_t Main = static_cast<std::size_t>(Current.FirstSequence) + Current.MainTrack;
		return Main < Set->Sequences.size() ? Set->Sequences[Main].Duration : 0;
	}

	bool FSprite::MainTrackTurnedBack() const
	{
		if (!Set || Animation < 0 || static_cast<std::size_t>(Animation) >= Set->Animations.size()) { return false; }
		const auto Main = Set->Animations[Animation].MainTrack;
		using namespace SpriteTrackFlags;
		return Main < Tracks.size() && (Tracks[Main].Flags & (Turned | JumpedForward)) == Turned;
	}

	void FSprite::SetTime(float RequestedTime, ISpriteEvents* Events)
	{
		const int32 Delta = TruncateToInt32(RequestedTime - Time);
		uint32 Steps = static_cast<uint32>(Delta);
		if (Delta < 0) { Steps += static_cast<uint32>(MainSequenceDuration()); }
		const int32 PreviousSpeed = Speed;
		Speed = std::max(0, std::bit_cast<int32>(Steps * 1000u));
		Step(Events);
		Speed = std::max(0, PreviousSpeed);
	}

	void FSprite::Step(ISpriteEvents* Events)
	{
		FadeColours(*this);
		if ((Flags & SpriteFlags::Playing) == 0)
		{
			return;
		}
		Flags &= ~SpriteFlags::KeyEnded;
		if ((Flags & SpriteFlags::NotPlayable) != 0 || Animation == -1)
		{
			return;
		}
		Flags &= ~StepClears;

		const int32 Elapsed = Speed;
		const std::size_t Count = Tracks.size();
		for (std::size_t Track = 0; Track < Count && Track < Tracks.size(); ++Track)
		{
			AdvanceTrack(*this, Tracks[Track], Elapsed, Events);
		}

		const float Steps = static_cast<float>(Elapsed) * 0.001f;
		if (Animation >= 0 && Set != nullptr)
		{
			const FSpriteAnimation& Current = Set->Animations[static_cast<std::size_t>(Animation)];
			if (MainTrackEnded(*this, Current))
			{
				const float Length = static_cast<float>(Set->Sequences[Current.FirstSequence + Current.MainTrack].Duration);
				Time = Length;
				TimeUnlooped = Length;
				TimeSinceSet = Steps + TimeSinceSet;
				return;
			}
		}
		Time = Steps + Time;
		TimeUnlooped = Steps + TimeUnlooped;
		TimeSinceSet = Steps + TimeSinceSet;
		if (MainTrackTurnedBack())
		{
			Time = LoopTime;
		}
	}
}
