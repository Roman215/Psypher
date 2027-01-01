#include "Sound/Cri/AtomReverb.h"

#include "Simulation/Math/SingleFloat.h"
#include "Support/AtomReverbCases.h"
#include "Support/AtomReverbDigests.h"
#include "Support/Outcome.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 CaseSeed = 0x52455642u;
	constexpr std::array<uint32, 4> OutputChannelCounts = {2, 6, 1, 4};
	constexpr std::array<uint32, 4> InputChannelCounts = {1, 2, 3, 6};
	constexpr uint32 MostFrames = 512;
	constexpr uint32 Process = 0;
	constexpr uint32 Silence = 1;

	float Sample(FXorShift32& Random)
	{
		return static_cast<float>(static_cast<int32>(Random.Below(1u << 16)) - 32768) / 32768.0f;
	}

	void WriteFloats(FOutcome& Out, const float* Values, uint32 Count)
	{
		for (uint32 Index = 0; Index < Count; ++Index)
		{
			Out.U32(Simulation::FloatBits(Values[Index]));
		}
	}

	/** A case drawn and run as the oracle's script draws and runs it. */
	std::string DigestCase(uint32 Index)
	{
		FXorShift32 Random(CaseSeed + Index);
		const uint32 Rate = Random.Below(4) == 0 ? 48000 : 8000 + Random.Below(8001);
		const uint32 Channels = OutputChannelCounts[Random.Below(4)];
		FAtomReverb Reverb(Channels, Rate);
		Reverb.SetParameters(DrawReverbParameters(Random).value_or(FAtomReverbParameters{}));

		std::array<std::vector<float>, 6> Inputs;
		std::array<std::vector<float>, 6> Outputs;
		std::array<float*, 6> InputPointers{};
		std::array<float*, 6> OutputPointers{};
		FOutcome Out;
		const uint32 Steps = 4 + Random.Below(5);
		for (uint32 Step = 0; Step < Steps; ++Step)
		{
			const uint32 Kind = Random.Below(3);
			if (Kind != Process && Kind != Silence)
			{
				Reverb.SetParameters(DrawReverbParameters(Random).value_or(FAtomReverbParameters{}));
				continue;
			}
			const uint32 Frames = 32 * (1 + Random.Below(MostFrames / 32));
			for (uint32 Channel = 0; Channel < 6; ++Channel)
			{
				Inputs[Channel].assign(MostFrames, 0.0f);
				Outputs[Channel].assign(MostFrames, 0.0f);
				InputPointers[Channel] = Inputs[Channel].data();
				OutputPointers[Channel] = Outputs[Channel].data();
			}
			uint32 Count = 0;
			uint32 Present = Frames;
			if (Kind == Process)
			{
				Count = InputChannelCounts[Random.Below(4)];
				if (Random.Below(4) == 0)
				{
					Present = 32 * Random.Below(Frames / 32 + 1);
				}
				for (uint32 Channel = 0; Channel < Count; ++Channel)
				{
					for (uint32 Frame = 0; Frame < Frames; ++Frame)
					{
						Inputs[Channel][Frame] = Sample(Random);
					}
				}
			}
			const FAtomReverbOutput Made = Reverb.Process(Count, Present, InputPointers, Frames, OutputPointers);
			Out.U32(Made.Channels);
			Out.U32(Made.Frames);
			for (uint32 Channel = 0; Channel < Made.Channels; ++Channel)
			{
				WriteFloats(Out, Outputs[Channel].data(), Made.Frames);
			}
			WriteFloats(Out, Inputs[0].data(), Frames);
		}
		return Out.Digest();
	}
}

TEST_CASE("CRI's reverb sounds as the original's", "[Sound][Cri]")
{
	for (uint32 Index = 0; Index < AtomReverbDigests::Reverb.size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(DigestCase(Index) == AtomReverbDigests::Reverb[Index]);
	}
}
