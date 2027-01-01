#include "Simulation/Sprites/SpriteKeyframes.h"

#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/SpriteInterpolation.h"

namespace Psypher::Simulation
{
	namespace
	{
		enum class EInterpolation : uint8
		{
			None = 0,
			Linear = 1,
			Cubic = 2,
		};

		/** How far into its keyframe the track is, 0 to 1: smoothly, or by whole runs of the keyframe's step. */
		float KeyTime(int32 Remaining, int32 Duration, int32 Step)
		{
			float Time = 0.0f;
			if (Step == 1)
			{
				Time = (static_cast<float>(Remaining) * -0.001f) / static_cast<float>(Duration);
				Time = Time + 1.0f;
			}
			else
			{
				const int32 Done = Duration - (Remaining + 999) / 1000;
				Time = static_cast<float>(Done - Done % Step) / static_cast<float>(Duration);
			}
			return 0.0f > Time ? 0.0f : MinimumOf(1.0f, Time);
		}

		uint8 ColourByte(float Value)
		{
			return static_cast<uint8>(TruncateToInt32(Value));
		}

		uint8 ClampedColourByte(float Value)
		{
			const int32 Whole = TruncateToInt32(Value);
			return Whole < 0 ? uint8{0} : Whole > 255 ? uint8{255} : static_cast<uint8>(Whole);
		}
	}

	void UpdateKeyTime(FSpriteTrack& Track, const FSpriteKey& Key)
	{
		const int32 Step = Key.Step;
		const int32 Duration = Key.Duration;
		if (Track.Time == -1.0f || Track.TimeStep != Step || Track.TimeDuration != Duration || Track.TimeRemaining != Track.Remaining)
		{
			const float Time = KeyTime(Track.Remaining, Duration, Step);
			Track.Time = Time;
			Track.TimeSquared = Time * Time;
			Track.TimeCubed = Time * Track.TimeSquared;
			Track.TimeStep = Step;
			Track.TimeDuration = Duration;
			Track.TimeRemaining = Track.Remaining;
		}
	}

	FSpriteTransform InterpolateTransform(const FSpriteAnimationSet& Set, const FSpriteKeyNeighbours& Keys, const FSpriteTrack& Track)
	{
		const FSpriteTransform& Current = Set.Transforms[Keys.Current->Transform];
		const auto Mode = static_cast<EInterpolation>(Keys.Current->TransformInterpolation);
		if (Mode == EInterpolation::Linear)
		{
			const FSpriteTransform& Next = Set.Transforms[Keys.Next->Transform];
			FSpriteTransform Result;
			for (std::size_t Axis = 0; Axis < 3; ++Axis)
			{
				Result.Position[Axis] = Linear(Current.Position[Axis], Next.Position[Axis], Track.Time);
				Result.Rotation[Axis] = Linear(Current.Rotation[Axis], Next.Rotation[Axis], Track.Time);
			}
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				Result.Scale[Axis] = Linear(Current.Scale[Axis], Next.Scale[Axis], Track.Time);
			}
			const auto Blend = [&](uint8 From, uint8 To) {
				const float Start = static_cast<float>(From);
				return ColourByte(Start + Track.Time * (static_cast<float>(To) - Start));
			};
			Result.Colour = FSpriteColour{Blend(Current.Colour.R, Next.Colour.R), Blend(Current.Colour.G, Next.Colour.G),
				Blend(Current.Colour.B, Next.Colour.B), Blend(Current.Colour.A, Next.Colour.A)};
			return Result;
		}
		if (Mode == EInterpolation::Cubic)
		{
			const FSpriteTransform& Previous = Set.Transforms[Keys.Previous->Transform];
			const FSpriteTransform& Next = Set.Transforms[Keys.Next->Transform];
			const FSpriteTransform& After = Set.Transforms[Keys.After->Transform];
			const FCubicWeights Weights = CubicWeights(Track);
			const auto Blend = [&](const auto& Field) { return Cubic(Weights, Field(Previous), Field(Current), Field(Next), Field(After)); };
			FSpriteTransform Result;
			for (std::size_t Axis = 0; Axis < 3; ++Axis)
			{
				Result.Position[Axis] = Blend([Axis](const FSpriteTransform& T) { return T.Position[Axis]; });
				Result.Rotation[Axis] = Blend([Axis](const FSpriteTransform& T) { return T.Rotation[Axis]; });
			}
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				Result.Scale[Axis] = Blend([Axis](const FSpriteTransform& T) { return T.Scale[Axis]; });
			}
			const auto Channel = [&](uint8 FSpriteColour::*Member) {
				const uint8 Kept = Current.Colour.*Member;
				if (Previous.Colour.*Member == Kept && Next.Colour.*Member == Kept && After.Colour.*Member == Kept)
				{
					return Kept;
				}
				return ClampedColourByte(Blend([Member](const FSpriteTransform& T) { return static_cast<float>(T.Colour.*Member); }));
			};
			Result.Colour = FSpriteColour{Channel(&FSpriteColour::R), Channel(&FSpriteColour::G), Channel(&FSpriteColour::B),
				Channel(&FSpriteColour::A)};
			return Result;
		}
		return Current;
	}

	std::array<float, 4> InterpolateFrameBounds(const FSpriteFrameNeighbours& Frames, const FSpriteKey& Key, const FSpriteTrack& Track)
	{
		const auto Mode = static_cast<EInterpolation>(Key.FrameInterpolation);
		std::array<float, 4> Bounds = Frames.Current->Bounds;
		if (Mode == EInterpolation::Linear)
		{
			for (std::size_t Index = 0; Index < 4; ++Index)
			{
				Bounds[Index] = Linear(Frames.Current->Bounds[Index], Frames.Next->Bounds[Index], Track.Time);
			}
		}
		else if (Mode == EInterpolation::Cubic)
		{
			const FCubicWeights Weights = CubicWeights(Track);
			for (std::size_t Index = 0; Index < 4; ++Index)
			{
				Bounds[Index] = Cubic(Weights, Frames.Previous->Bounds[Index], Frames.Current->Bounds[Index],
					Frames.Next->Bounds[Index], Frames.After->Bounds[Index]);
			}
		}
		return Bounds;
	}
}
