#include "Sound/Cri/AtomDelayLines.h"

#include <algorithm>

namespace Psypher::Cri
{
	namespace
	{
		/** The frames a fading delay's length change cross-fades over. */
		constexpr uint32 FadeFrames = 0x200;

		/** The read position Delay frames behind Write in a ring of Length frames (Write itself for no delay). */
		uint32 Behind(uint32 Write, uint32 Delay, uint32 Length)
		{
			return Delay != 0 ? (Write - Delay + Length) % Length : Write;
		}
	}

	void FAtomDelayLine::Initialize(uint32 RingChannels, uint32 MaximumDelay)
	{
		Delay = MaximumDelay >> 1;
		Maximum = MaximumDelay;
		Write = MaximumDelay >> 1;
		Read = 0;
		Channels = RingChannels;
		Length = (MaximumDelay + 0x10F) & 0xFFFFFFF0u;
		Frames.assign(static_cast<std::size_t>(Length) * RingChannels, 0.0f);
	}

	void FAtomDelayLine::SetDelay(uint32 NewDelay)
	{
		Delay = std::min(NewDelay, Maximum);
		Read = Behind(Write, Delay, Length);
	}

	void FAtomDelayLine::WriteFrames(uint32 Count, std::span<float* const> Buffers)
	{
		for (uint32 Done = 0; Done < Count;)
		{
			const uint32 Run = std::min(Count - Done, Length - Write);
			const uint32 At = (Write + Done) % Length;
			for (uint32 Channel = 0; Channel < Channels; ++Channel)
			{
				std::copy_n(Buffers[Channel] + Done, Run, Ring(Channel) + At);
			}
			Done += Run;
		}
		Write = (Write + Count) % Length;
	}

	void FAtomDelayLine::ReadFrames(uint32 Count, std::span<float* const> Buffers)
	{
		for (uint32 Done = 0; Done < Count;)
		{
			const uint32 Run = std::min(Count - Done, Length - Read);
			const uint32 At = (Read + Done) % Length;
			for (uint32 Channel = 0; Channel < Channels; ++Channel)
			{
				std::copy_n(Ring(Channel) + At, Run, Buffers[Channel] + Done);
			}
			Done += Run;
		}
		Read = (Read + Count) % Length;
	}

	void FAtomDelayLine::Pass(uint32 Count, float* Channel)
	{
		float* const Buffers[] = {Channel};
		WriteFrames(Count, Buffers);
		ReadFrames(Count, Buffers);
	}

	void FAtomFadingDelay::Initialize(uint32 RingChannels, uint32 MaximumDelay)
	{
		FAtomDelayLine::Initialize(RingChannels, MaximumDelay);
		Target = Delay;
		Progress = 0;
		FadeLength = FadeFrames;
	}

	void FAtomFadingDelay::SetTarget(uint32 NewTarget)
	{
		Target = std::min(NewTarget, Length);
		Progress = 0;
	}

	void FAtomFadingDelay::Process(uint32 Count, std::span<float* const> Buffers)
	{
		uint32 Done = 0;
		if (Delay != Target)
		{
			const float Step = 1.0f / static_cast<float>(FadeLength);
			while (Done < Count && FadeLength != Progress)
			{
				const uint32 Fading = FadeLength - Progress;
				const uint32 NewRead = (Write - Target + Length) % Length;
				uint32 Run = std::min({Count - Done, Fading, Length - Write, Length - Read, Length - NewRead});
				const float Fade = static_cast<float>(Progress) / static_cast<float>(FadeLength);
				for (uint32 Channel = 0; Channel < Channels; ++Channel)
				{
					float* const Buffer = Buffers[Channel] + Done;
					float* const Old = Ring(Channel) + Read;
					float* const New = Ring(Channel) + NewRead;
					float* const Into = Ring(Channel) + Write;
					float In = Fade;
					float Out = 1.0f - Fade;
					for (uint32 Frame = 0; Frame < Run; ++Frame)
					{
						Into[Frame] = Buffer[Frame];
						const float FromOld = Out * Old[Frame];
						const float FromNew = In * New[Frame];
						In = In + Step;
						Out = Out - Step;
						Buffer[Frame] = FromOld + FromNew;
					}
				}
				Read = (Read + Run) % Length;
				Write = (Write + Run) % Length;
				Done += Run;
				Progress += Run;
			}
			if (FadeLength <= Progress)
			{
				Delay = std::min(Target, Maximum);
				Read = Behind(Write, Delay, Length);
			}
		}
		while (Done < Count)
		{
			const uint32 Run = std::min({Count - Done, Length - Read, Length - Write});
			for (uint32 Channel = 0; Channel < Channels; ++Channel)
			{
				float* const Buffer = Buffers[Channel] + Done;
				float* const From = Ring(Channel) + Read;
				float* const Into = Ring(Channel) + Write;
				for (uint32 Frame = 0; Frame < Run; ++Frame)
				{
					Into[Frame] = Buffer[Frame];
					Buffer[Frame] = From[Frame];
				}
			}
			Read = (Read + Run) % Length;
			Write = (Write + Run) % Length;
			Done += Run;
		}
	}

	void FAtomAllpass::Set(uint32 NewDelay, float NewCoefficient)
	{
		Delay = std::min(std::max(NewDelay, 16u), Maximum);
		Read = Behind(Write, Delay, Length);
		const float Upper = NewCoefficient < 0.99f ? NewCoefficient : 0.99f;
		Coefficient = Upper > -0.99f ? Upper : -0.99f;
	}

	void FAtomAllpass::Process(uint32 Count, float* Channel)
	{
		const float G = Coefficient;
		const float Through = 1.0f - G * G;
		for (uint32 Done = 0; Done < Count;)
		{
			const uint32 Run = std::min({Count - Done, Length - Write, Length - Read});
			const float* const From = Ring(0) + Read;
			float* const Into = Ring(0) + Write;
			float* const Buffer = Channel + Done;
			for (uint32 Frame = 0; Frame < Run; ++Frame)
			{
				const float Delayed = From[Frame];
				const float In = Buffer[Frame];
				Into[Frame] = G * Delayed + In;
				Buffer[Frame] = Through * Delayed - G * In;
			}
			Read = (Read + Run) % Length;
			Write = (Write + Run) % Length;
			Done += Run;
		}
	}
}
