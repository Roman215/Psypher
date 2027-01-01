#include "Sound/Cri/AtomRouting.h"

#include "Simulation/Math/SingleFloat.h"
#include "Support/AtomMixDigests.h"
#include "Support/Outcome.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <memory>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 CaseSeed = 0x4D495852u;
	constexpr uint32 BusCount = 4;
	constexpr std::array<uint32, 5> FrameCounts = {0, 16, 32, 96, 256};

	/** A sample in [-1, 1): a 23-bit signed integer over 2^22. */
	float Sample(FXorShift32& Random)
	{
		const int32 Value = static_cast<int32>(Random.Next());
		return static_cast<float>(Value >> 9) / static_cast<float>(1 << 22);
	}

	/** A level or gain: 0 a quarter of the time, 1 a quarter, else 0 to 2 in 64ths. */
	float Level(FXorShift32& Random)
	{
		const uint32 Pick = Random.Below(4);
		if (Pick < 2)
		{
			return static_cast<float>(Pick);
		}
		return static_cast<float>(Random.Below(129)) / 64.0f;
	}

	void Floats(FOutcome& Out, const float* Values, size_t Count)
	{
		for (size_t Index = 0; Index < Count; ++Index)
		{
			Out.U32(Simulation::FloatBits(Values[Index]));
		}
	}

	/** A case drawn and run as the oracle's script draws and runs it. */
	std::string DigestCase(uint32 Index)
	{
		FXorShift32 Random(CaseSeed + Index);
		const uint32 Channels = 1 + Random.Below(8);
		const uint32 Pick = Random.Below(static_cast<uint32>(FrameCounts.size()) + 1);
		const uint32 Frames = Pick < FrameCounts.size() ? FrameCounts[Pick] : 1 + Random.Below(256);

		FAtomRouting Routing;
		Routing.bChanged = Random.Below(2) == 1;
		for (FAtomSend& Send : Routing.Sends)
		{
			Send.Bus = Random.Below(2) == 0 ? -1 : static_cast<int8>(Random.Below(BusCount + 1));
			Send.Level = Level(Random);
			Send.TargetLevel = Level(Random);
			Send.Kind = static_cast<uint8>(Random.Below(4));
		}
		Routing.Gain = Level(Random);
		Routing.TargetGain = Level(Random);
		for (auto* Matrix : {&Routing.Matrix, &Routing.TargetMatrix})
		{
			for (float& Value : *Matrix)
			{
				Value = Random.Below(3) == 0 ? 0.0f : static_cast<float>(static_cast<int32>(Random.Below(513)) - 256) / 256.0f;
			}
		}

		auto Buses = std::make_unique<std::array<FAtomBusBuffer, BusCount>>();
		std::array<FAtomBusBuffer*, BusCount + 1> Table{};
		for (uint32 Bus = 0; Bus < BusCount; ++Bus)
		{
			FAtomBusBuffer& Buffer = (*Buses)[Bus];
			Buffer.Channels = Random.Below(9);
			Buffer.Frames = Random.Below(9) * 32;
			for (auto& Speaker : Buffer.Samples)
			{
				for (float& Value : Speaker)
				{
					Value = Sample(Random);
				}
			}
			Table[Bus] = &Buffer;
		}
		std::vector<std::vector<float>> Input(Channels);
		std::array<const float*, AtomSpeakers> Pointers{};
		for (uint32 Channel = 0; Channel < Channels; ++Channel)
		{
			Input[Channel].resize(Frames + 1);
			for (uint32 Frame = 0; Frame < Frames; ++Frame)
			{
				Input[Channel][Frame] = Sample(Random);
			}
			Pointers[Channel] = Input[Channel].data();
		}

		MixRouting(Routing, Table, Channels, Frames, std::span(Pointers).first(Channels));

		FOutcome Out;
		for (const FAtomBusBuffer& Buffer : *Buses)
		{
			Out.U32(Buffer.Channels);
			Out.U32(Buffer.Frames);
			for (const auto& Speaker : Buffer.Samples)
			{
				Floats(Out, Speaker.data(), Speaker.size());
			}
		}
		for (const FAtomSend& Send : Routing.Sends)
		{
			Out.U32(Simulation::FloatBits(Send.Level));
		}
		Out.U32(Simulation::FloatBits(Routing.Gain));
		Floats(Out, Routing.Matrix.data(), Routing.Matrix.size());
		Out.U8(Routing.bChanged ? 1 : 0);
		Out.U8(Routing.bPlain ? 1 : 0);
		return Out.Digest();
	}
}

TEST_CASE("A routing mixes into its buses as the original mixes it, steady and ramped", "[Sound][Cri][AtomRouting]")
{
	for (uint32 Index = 0; Index < AtomMixDigests::Routing.size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(DigestCase(Index) == AtomMixDigests::Routing[Index]);
	}
}
