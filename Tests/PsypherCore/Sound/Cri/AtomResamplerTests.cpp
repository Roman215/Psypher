#include "Sound/Cri/AtomResampler.h"

#include "Simulation/Math/SingleFloat.h"
#include "Support/AtomResampleDigests.h"
#include "Support/Outcome.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 CaseSeed = 0x52534D50u;
	constexpr std::array<int32, 7> Rates = {22050, 24000, 27989, 32000, 44100, 96000, 11025};
	constexpr int32 OutputRate = 48000;

	/** A sample in [-1, 1): a 23-bit signed integer over 2^22. */
	float Sample(FXorShift32& Random)
	{
		const int32 Value = static_cast<int32>(Random.Next());
		return static_cast<float>(Value >> 9) / static_cast<float>(1 << 22);
	}

	void State(FOutcome& Out, const FAtomResampler& Resampler)
	{
		Out.U32(static_cast<uint32>(Resampler.HeldBack));
		Out.U32(static_cast<uint32>(Resampler.Step));
		Out.U32(static_cast<uint32>(Resampler.Position));
	}

	struct FCall
	{
		uint32 Available = 0;
		uint32 Requested = 0;
		std::vector<std::vector<float>> Samples;
	};

	/** A case drawn and run as the oracle's script draws and runs it. */
	std::string DigestCase(uint32 Index)
	{
		FXorShift32 Random(CaseSeed + Index);
		uint32 Channels = 1 + Random.Below(3);
		if (Channels == 3)
		{
			Channels += Random.Below(6);
		}
		const uint32 Pick = Random.Below(static_cast<uint32>(Rates.size()) + 2);
		int32 Rate = OutputRate;
		if (Pick < Rates.size())
		{
			Rate = Rates[Pick];
		}
		else if (Pick > Rates.size())
		{
			Rate = 1000 + static_cast<int32>(Random.Below(500000));
		}
		std::vector<FCall> Calls(1 + Random.Below(4));
		for (FCall& Call : Calls)
		{
			Call.Requested = 1 + Random.Below(256);
			Call.Available = Random.Below(301);
			Call.Samples.resize(Channels);
			for (std::vector<float>& Samples : Call.Samples)
			{
				Samples.resize(Call.Available);
				for (float& Value : Samples)
				{
					Value = Sample(Random);
				}
			}
		}

		FAtomResampler Resampler = FAtomResampler::Made(Channels);
		Resampler.SetRate(Rate, OutputRate);
		FOutcome Out;
		State(Out, Resampler);
		for (const FCall& Call : Calls)
		{
			const uint32 Frames = std::min(Call.Available, Resampler.InputFor(Call.Requested));
			std::vector<std::vector<float>> Input(Channels);
			std::vector<std::vector<float>> Output(Channels, std::vector<float>(256));
			std::array<const float*, FAtomResampler::MaximumChannels> InputPointers{};
			std::array<float*, FAtomResampler::MaximumChannels> OutputPointers{};
			for (uint32 Channel = 0; Channel < Channels; ++Channel)
			{
				Input[Channel].assign(Call.Samples[Channel].begin(), Call.Samples[Channel].begin() + Frames);
				Input[Channel].push_back(0.0f);
				InputPointers[Channel] = Input[Channel].data();
				OutputPointers[Channel] = Output[Channel].data();
			}
			const FAtomResampled Made = Resampler.Resample(Channels, Frames, std::span(InputPointers).first(Channels),
				Call.Requested, std::span(OutputPointers).first(Channels));
			Out.U32(Frames);
			Out.U32(Made.Frames);
			Out.U32(Made.Channels);
			for (uint32 Channel = 0; Channel < Channels; ++Channel)
			{
				for (uint32 Frame = 0; Frame < Made.Frames; ++Frame)
				{
					Out.U32(Simulation::FloatBits(Output[Channel][Frame]));
				}
			}
			State(Out, Resampler);
			for (uint32 Channel = 0; Channel < Channels; ++Channel)
			{
				for (const float Value : Resampler.History[Channel])
				{
					Out.U32(Simulation::FloatBits(Value));
				}
			}
		}
		return Out.Digest();
	}
}

TEST_CASE("The resampler brings a voice's rate to the mixer's as the original does", "[Sound][Cri][AtomResampler]")
{
	for (uint32 Index = 0; Index < AtomResampleDigests::Resample.size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(DigestCase(Index) == AtomResampleDigests::Resample[Index]);
	}
}
