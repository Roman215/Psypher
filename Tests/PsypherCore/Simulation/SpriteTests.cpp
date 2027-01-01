#include "Simulation/Math/SineCosine.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/Sprite.h"

#include "Support/Outcome.h"
#include "Support/SpriteCases.h"
#include "Support/SpriteDigests.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Simulation;
using namespace Psypher::Tests;

namespace
{
	/** The events a case's sprite raises, kept until the next state is digested. */
	class FEventLog final : public ISpriteEvents
	{
	public:
		void OnSpriteEvent(const FSpriteEventValues& Values) override { Events.push_back(Values); }

		std::vector<FSpriteEventValues> Events;
	};

	/** A float as the oracle's script digests one: its bits, a negative zero as a positive one. */
	void Float(FOutcome& Outcome, float Value)
	{
		const uint32 Bits = FloatBits(Value);
		Outcome.U32(Bits == 0x80000000u ? 0u : Bits);
	}

	void Colour(FOutcome& Outcome, const FSpriteColour& Colour)
	{
		Outcome.U8(Colour.R);
		Outcome.U8(Colour.G);
		Outcome.U8(Colour.B);
		Outcome.U8(Colour.A);
	}

	void ClockState(FOutcome& Outcome, const FSprite& Sprite, FEventLog& Log)
	{
		Outcome.U32(Sprite.Flags);
		Outcome.U16(static_cast<uint16>(Sprite.Animation));
		Outcome.U16(static_cast<uint16>(Sprite.PreviousAnimation));
		for (const FSpriteColour& Value : Sprite.Colours)
		{
			Colour(Outcome, Value);
		}
		for (const int16 Fade : Sprite.ColourFades)
		{
			Outcome.U16(static_cast<uint16>(Fade));
		}
		Outcome.U16(static_cast<uint16>(Sprite.Tracks.size()));
		for (const FSpriteTrack& Track : Sprite.Tracks)
		{
			Outcome.U16(Track.Sequence);
			Outcome.U16(static_cast<uint16>(Track.Key));
			Outcome.U8(static_cast<uint8>(Track.Start));
			Outcome.U32(static_cast<uint32>(Track.Remaining));
			Outcome.U16(Track.Duration);
			Outcome.U16(Track.Flags);
		}
		Outcome.U8(static_cast<uint32>(Log.Events.size()));
		for (const FSpriteEventValues& Event : Log.Events)
		{
			Outcome.U32(Event[0]);
			Outcome.U16(Event[1]);
			Outcome.U16(Event[2]);
			Outcome.U32(Event[3]);
		}
		Log.Events.clear();
	}

	void PoseState(FOutcome& Outcome, const FSprite& Sprite)
	{
		for (const float Timer : {Sprite.LoopTime, Sprite.Time, Sprite.TimeUnlooped, Sprite.TimeSinceSet})
		{
			Float(Outcome, Timer);
		}
		Outcome.U16(Sprite.BoxesUsed);
		for (const FSpriteTrack& Track : Sprite.Tracks)
		{
			for (const FMatrix44* Matrix : {&Track.Local, &Track.World})
			{
				for (const std::array<float, 4>& Row : Matrix->Rows)
				{
					for (const float Value : Row)
					{
						Float(Outcome, Value);
					}
				}
			}
			for (const float Value : Track.FrameBounds)
			{
				Float(Outcome, Value);
			}
			for (const float Value : Track.Bounds)
			{
				Float(Outcome, Value);
			}
			Colour(Outcome, Track.KeyColour);
			Colour(Outcome, Track.Colour);
			Outcome.U32(static_cast<uint32>(Track.Priority));
			Outcome.U32(static_cast<uint32>(Track.Depth));
			Outcome.U16(static_cast<uint16>(Track.DisplayList));
			Outcome.U16(Track.Flags);
			Outcome.U8(static_cast<uint8>(Track.LayerOffset));
		}
		for (uint16 Index = 0; Index < Sprite.BoxesUsed; ++Index)
		{
			const FSpriteBoxResult& Result = Sprite.Boxes[Index];
			Outcome.U16(Result.Track);
			Outcome.U16(Result.Box.Shape);
			Outcome.U8(Result.Box.Group);
			Outcome.U8(Result.Box.Flags);
			Outcome.U32(Result.Box.Kind);
			if ((Result.Box.Flags & 1) == 0)
			{
				for (const FSpritePoint& Corner : Result.Corners)
				{
					Float(Outcome, Corner.X);
					Float(Outcome, Corner.Y);
				}
				for (const std::array<float, 3>& Edge : Result.Edges)
				{
					for (const float Value : Edge)
					{
						Float(Outcome, Value);
					}
				}
			}
		}
	}

	/** The animation set (with the case's start time), then the case's steps, the state digested after each. */
	std::string ClockDigest(uint32 Index)
	{
		FSpriteCase Case;
		MakeSpriteCase(Index, Case);
		FEventLog Log;
		FOutcome Outcome;
		Outcome.U8(Case.Sprite.SetAnimation(Case.Animation, Case.StartTime, &Log) ? 1u : 0u);
		ClockState(Outcome, Case.Sprite, Log);
		for (uint32 Step = 0; Step < Case.Steps; ++Step)
		{
			Case.Sprite.Step(&Log);
			ClockState(Outcome, Case.Sprite, Log);
		}
		return Outcome.Digest();
	}

	/** The animation set, then each step posed and stepped, the pose digested after each. */
	std::string PoseDigest(uint32 Index)
	{
		FSpriteCase Case;
		MakeSpriteCase(Index, Case);
		FEventLog Log;
		FOutcome Outcome;
		Case.Sprite.SetAnimation(Case.Animation, Case.StartTime, &Log);
		for (uint32 Step = 0; Step < Case.Steps; ++Step)
		{
			Case.Sprite.Update(true, &Log);
			PoseState(Outcome, Case.Sprite);
		}
		return Outcome.Digest();
	}
}

TEST_CASE("A sprite's clock runs as the original on both builds", "[Simulation]")
{
	for (uint32 Index = 0; Index < SpriteDigests::Clock.size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(ClockDigest(Index) == SpriteDigests::Clock[Index]);
	}
}

TEST_CASE("A sprite's poses, times and collision boxes are the original's", "[Simulation]")
{
	for (uint32 Index = 0; Index < SpriteDigests::Pose.size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(PoseDigest(Index) == SpriteDigests::Pose[Index]);
	}
}

TEST_CASE("The sine and cosine are the original's from tiny angles to many turns", "[Simulation]")
{
	constexpr uint32 SineSeed = 0x53494E45u;
	constexpr uint32 Angles = 64;
	for (uint32 Index = 0; Index < SpriteDigests::Sine.size(); ++Index)
	{
		INFO("case " << Index);
		FXorShift32 Random(SineSeed + Index);
		FOutcome Outcome;
		for (uint32 Angle = 0; Angle < Angles; ++Angle)
		{
			const uint32 Sign = Random.Below(2) << 31;
			const uint32 Exponent = (117 + Random.Below(20)) << 23;
			const FSineCosine Result = SineCosine(FloatFromBits(Sign | Exponent | (Random.Next() & 0x7FFFFFu)));
			Float(Outcome, Result.Cosine);
			Float(Outcome, Result.Sine);
		}
		CHECK(Outcome.Digest() == SpriteDigests::Sine[Index]);
	}
}
