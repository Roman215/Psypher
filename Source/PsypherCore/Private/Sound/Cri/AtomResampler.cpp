#include "Sound/Cri/AtomResampler.h"

namespace Psypher::Cri
{
	namespace
	{
		/** 2 to the power -12: a position's fraction made a fraction of one. */
		constexpr float FractionScale = 0.00024414063f;
		constexpr int32 HistoryOffset = 8 * FAtomResampler::Unity;

		float Fraction(int32 Position)
		{
			return static_cast<float>(static_cast<uint32>(Position) & 0xFFF);
		}

		uint32 InputIndex(int32 Position)
		{
			return static_cast<uint32>(Position) >> 12;
		}

		// The library's paths for one channel and for two order their products differently from the general one;
		// with a fraction a power of two apart, they differ only where a result is subnormal, which is kept.
		int32 ResampleOne(FAtomResampler& Resampler, int32 Position, uint32 Count, const float* In, float* Out)
		{
			const std::array<float, FAtomResampler::HistoryFrames>& History = Resampler.History[0];
			uint32 Frame = 0;
			while (Position < 0)
			{
				const int32 Shifted = Position + HistoryOffset;
				const int32 Index = Shifted >> 12;
				Position += Resampler.Step;
				Out[Frame] = History[Index]
					+ Fraction(Shifted) * (History[Index + 1] - History[Index]) * FractionScale;
				if (Count <= ++Frame)
				{
					break;
				}
			}
			const uint32 Fours = ((Count - Frame) & ~3u) + Frame;
			for (; Frame < Fours; ++Frame)
			{
				const uint32 Index = InputIndex(Position);
				Out[Frame] = In[Index] + Fraction(Position) * FractionScale * (In[Index + 1] - In[Index]);
				Position += Resampler.Step;
			}
			for (; Frame < Count; ++Frame)
			{
				const uint32 Index = InputIndex(Position);
				Out[Frame] = In[Index] + Fraction(Position) * (In[Index + 1] - In[Index]) * FractionScale;
				Position += Resampler.Step;
			}
			return Position;
		}

		int32 ResampleTwo(FAtomResampler& Resampler, int32 Position, uint32 Count, std::span<const float* const> In,
			std::span<float* const> Out)
		{
			uint32 Frame = 0;
			while (Position < 0)
			{
				const int32 Shifted = Position + HistoryOffset;
				const int32 Index = Shifted >> 12;
				Position += Resampler.Step;
				const float Weight = Fraction(Shifted) * FractionScale;
				const auto& First = Resampler.History[0];
				const auto& Second = Resampler.History[1];
				Out[0][Frame] = First[Index] + (First[Index + 1] - First[Index]) * Weight;
				Out[1][Frame] = Second[Index] + Weight * (Second[Index + 1] - Second[Index]);
				if (Count <= ++Frame)
				{
					break;
				}
			}
			for (; Frame < Count; ++Frame)
			{
				const uint32 Index = InputIndex(Position);
				const float Weight = Fraction(Position) * FractionScale;
				for (uint32 Channel = 0; Channel < 2; ++Channel)
				{
					const float* Samples = In[Channel];
					Out[Channel][Frame] = Samples[Index] + Weight * (Samples[Index + 1] - Samples[Index]);
				}
				Position += Resampler.Step;
			}
			return Position;
		}

		int32 ResampleMany(FAtomResampler& Resampler, uint32 Channels, int32 Position, uint32 Count,
			std::span<const float* const> In, std::span<float* const> Out)
		{
			uint32 Frame = 0;
			if (Count != 0)
			{
				while (Position < 0)
				{
					const int32 Shifted = Position + HistoryOffset;
					const int32 Index = Shifted >> 12;
					for (uint32 Channel = 0; Channel < Channels; ++Channel)
					{
						const auto& History = Resampler.History[Channel];
						Out[Channel][Frame] = History[Index]
							+ Fraction(Shifted) * FractionScale * (History[Index + 1] - History[Index]);
					}
					Position += Resampler.Step;
					if (Count <= ++Frame)
					{
						break;
					}
				}
			}
			for (; Frame < Count; ++Frame)
			{
				const int32 Index = Position >> 12;
				for (uint32 Channel = 0; Channel < Channels; ++Channel)
				{
					const float* Samples = In[Channel];
					Out[Channel][Frame] = Samples[Index]
						+ Fraction(Position) * FractionScale * (Samples[Index + 1] - Samples[Index]);
				}
				Position += Resampler.Step;
			}
			return Position;
		}

		/** The history after the input: its last eight frames, the older history before them when it was shorter. */
		void Carry(std::array<float, FAtomResampler::HistoryFrames>& History, const float* In, uint32 Frames)
		{
			if (Frames < 8)
			{
				for (uint32 Index = 0; Index < 8 - Frames; ++Index)
				{
					History[Index] = History[Index + Frames];
				}
				for (uint32 Index = 8 - Frames; Index < 8; ++Index)
				{
					History[Index] = In[Index + Frames - 8];
				}
				return;
			}
			for (uint32 Index = 0; Index < 8; ++Index)
			{
				History[Index] = In[Frames - 8 + Index];
			}
		}
	}

	FAtomResampler FAtomResampler::Made(uint32 Channels)
	{
		FAtomResampler Resampler;
		Resampler.Channels = Channels;
		return Resampler;
	}

	void FAtomResampler::Reset()
	{
		Position = 0;
		for (uint32 Channel = 0; Channel < Channels && Channel < MaximumChannels; ++Channel)
		{
			History[Channel].fill(0.0f);
		}
	}

	void FAtomResampler::SetRate(int32 Rate, int32 OutputRate)
	{
		const int32 Limited = OutputRate * 8 > Rate ? Rate : OutputRate * 8;
		const int32 Wanted = static_cast<int32>(static_cast<uint32>(Limited) << 12) / OutputRate;
		Step = Wanted > 0 ? Wanted : 1;
		if (Step >= Unity)
		{
			HeldBack = 0;
			if (Step == Unity)
			{
				Position = 0;
				for (uint32 Channel = 0; Channel < Channels && Channel < MaximumChannels; ++Channel)
				{
					History[Channel].fill(0.0f);
				}
			}
			return;
		}
		HeldBack = Unity / Step;
	}

	uint32 FAtomResampler::InputFor(uint32 Frames) const
	{
		if (!Converts())
		{
			return Frames;
		}
		return (static_cast<uint32>(Step) * Frames + 0x8000u + static_cast<uint32>(Position)) >> 12;
	}

	FAtomResampled FAtomResampler::Resample(uint32 Count, uint32 InputFrames, std::span<const float* const> Input,
		uint32 Requested, std::span<float* const> Output)
	{
		const int32 Available = static_cast<int32>((InputFrames << 12) - static_cast<uint32>(Position)) / Step;
		const int32 Allowed = Available - HeldBack;
		const int32 Made = static_cast<int32>(Requested) <= Allowed ? static_cast<int32>(Requested) : Allowed;
		if (Made < 1)
		{
			return {};
		}
		for (uint32 Channel = 0; Channel < Count; ++Channel)
		{
			History[Channel][8] = Input[Channel][0];
		}
		const auto Frames = static_cast<uint32>(Made);
		int32 Next = 0;
		if (Count == 1)
		{
			Next = ResampleOne(*this, Position, Frames, Input[0], Output[0]);
		}
		else if (Count == 2)
		{
			Next = ResampleTwo(*this, Position, Frames, Input, Output);
		}
		else
		{
			Next = ResampleMany(*this, Count, Position, Frames, Input, Output);
		}
		for (uint32 Channel = 0; Channel < Count; ++Channel)
		{
			Carry(History[Channel], Input[Channel], InputFrames);
		}
		Position = static_cast<int32>(static_cast<uint32>(Next) - (InputFrames << 12));
		return {Count, Frames};
	}
}
