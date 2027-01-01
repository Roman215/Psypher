#include "Sound/Cri/AtomPanning.h"

#include "Data/AtomPanTableData.h"
#include "Simulation/Math/SingleFloat.h"

#include <span>

namespace Psypher::Cri
{
	namespace
	{
		using AtomPanTableData::Speakers;

		constexpr uint32 SpeakerCount = static_cast<uint32>(std::size(Speakers));
		constexpr float QuarterTurn = 1.57079637f;
		/** What a span between two speakers at the same angle is taken as, so that it divides. */
		constexpr float LeastSpan = 9.99999997e-07f;
		/** A pair's share of the centre and low-frequency levels: -3 dB. */
		constexpr float PairShare = 0.707945764f;
		constexpr uint32 Centre = 2;
		constexpr uint32 LowFrequency = 3;

		float LibrarySine(float X)
		{
			const float X2 = X * X;
			const float X3 = X2 * X;
			const float Third = X3 / -6.0f;
			const float X5 = X2 * X3;
			const float Fifth = X5 / 120.0f;
			const float X7 = X2 * X5;
			const float Seventh = X7 / -5040.0f;
			const float X9 = X2 * X7;
			const float Ninth = X9 / 362880.0f;
			return (((X + Third) + Fifth) + Seventh) + Ninth;
		}

		float LibraryCosine(float X)
		{
			const float Y = X * X;
			float Sum = Y * -0.5f;
			const float Y2 = Y * Y;
			const float Fourth = Y2 / 24.0f;
			const float Y3 = Y * Y2;
			const float Sixth = Y3 / -720.0f;
			Sum = Sum + 1.0f;
			const float Y4 = Y * Y3;
			const float Eighth = Y4 / 40320.0f;
			Sum = Sum + Fourth;
			Sum = Sum + Sixth;
			return Sum + Eighth;
		}

		/** The share of the ring's speaker Index at Angle: rising from the one before it, falling to the one after. */
		float SpeakerGain(float Angle, uint32 Index)
		{
			float Here = Speakers[Index].Angle;
			float Before = Speakers[(Index > 0 ? Index : SpeakerCount) - 1].Angle;
			if (Before > Here)
			{
				if (Angle > Before)
				{
					Angle += -360.0f;
				}
				Before += -360.0f;
			}
			float After = Speakers[Index + 1 < SpeakerCount ? Index + 1 : 0].Angle;
			if (Here > After)
			{
				if (After > Angle)
				{
					Angle += 360.0f;
				}
				After += 360.0f;
			}
			float Gain = 0.0f;
			if (Angle > Before && Here >= Angle)
			{
				const float Span = Here - Before;
				Gain = LibrarySine((Angle - Before) / (Span == 0.0f ? LeastSpan : Span) * QuarterTurn);
			}
			else if (Angle >= Here && After > Angle)
			{
				const float Span = After - Here;
				Gain = LibraryCosine((Angle - Here) / (Span == 0.0f ? LeastSpan : Span) * QuarterTurn);
			}
			if (Gain > 1.0f)
			{
				Gain = 1.0f;
			}
			return Gain * Speakers[Index].Weight;
		}
	}

	FAtomSpeakerLevels PanLevels(uint32 Channels, float Angle, float CentreLevel, float LowFrequencyLevel)
	{
		FAtomSpeakerLevels Levels{};
		const std::span<const float> Own = Channels == 1 ? std::span<const float>(AtomPanTableData::MonoAngles)
			: std::span<const float>(AtomPanTableData::StereoAngles);
		for (uint32 Channel = 0; Channel < Channels && Channel < Own.size(); ++Channel)
		{
			// The library's interior distance and pan volume, which the game never sets, leave each speaker's gain whole.
			float Placed = 1.0f * Own[Channel] + Angle;
			while (Placed > 180.0f)
			{
				Placed += -360.0f;
			}
			while (Placed < -180.0f)
			{
				Placed += 360.0f;
			}
			for (uint32 Index = 0; Index < SpeakerCount; ++Index)
			{
				float& Level = Levels[Channel][Speakers[Index].Output];
				Level = SpeakerGain(Placed, Index) + Level;
			}
		}
		if (Channels == 1)
		{
			if (CentreLevel != 0.0f)
			{
				Levels[0][Centre] = CentreLevel + Levels[0][Centre];
			}
			if (LowFrequencyLevel != 0.0f)
			{
				Levels[0][LowFrequency] = LowFrequencyLevel + Levels[0][LowFrequency];
			}
		}
		else if (Channels == 2)
		{
			for (uint32 Channel = 0; Channel < 2; ++Channel)
			{
				if (CentreLevel != 0.0f)
				{
					Levels[Channel][Centre] = CentreLevel * PairShare + Levels[Channel][Centre];
				}
				if (LowFrequencyLevel != 0.0f)
				{
					Levels[Channel][LowFrequency] = LowFrequencyLevel * PairShare + Levels[Channel][LowFrequency];
				}
			}
		}
		return Levels;
	}
}
