#include "Sound/Cri/AtomEnvelope.h"

#include "Simulation/Math/SingleFloat.h"
#include "Support/AtomEnvelopeDigests.h"
#include "Support/Outcome.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <string>

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 CaseSeed = 0x454E5650u;
	constexpr std::array<uint32, 4> Advances = {0, 16, 96, 256};

	float Time(FXorShift32& Random)
	{
		return Random.Below(4) == 0 ? 0.0f : static_cast<float>(Random.Below(8001)) / 4.0f;
	}

	/** A case drawn and run as the oracle's script draws and runs it. */
	std::string DigestCase(uint32 Index)
	{
		FXorShift32 Random(CaseSeed + Index);
		const uint32 Rate = Random.Below(4) != 0 ? 48000 : 8000 + Random.Below(88001);
		FAtomEnvelope Envelope = FAtomEnvelope::Made(Rate);
		for (uint32 Parameter = 0; Parameter < 4; ++Parameter)
		{
			Envelope.Set(static_cast<EAtomEnvelopeParameter>(Parameter), Time(Random));
		}
		Envelope.Set(EAtomEnvelopeParameter::Sustain, static_cast<float>(Random.Below(65)) / 64.0f);

		FOutcome Out;
		const uint32 Steps = 1 + Random.Below(12);
		for (uint32 Step = 0; Step < Steps; ++Step)
		{
			const uint32 Kind = Random.Below(4);
			if (Kind == 0)
			{
				Envelope.Start();
			}
			else if (Kind == 1)
			{
				Envelope.Release();
			}
			else
			{
				const uint32 Pick = Random.Below(static_cast<uint32>(Advances.size()) + 1);
				Envelope.Advance(Pick < Advances.size() ? Advances[Pick] : 1 + Random.Below(2000));
			}
			Out.U32(Simulation::FloatBits(Envelope.Level));
			Out.U32(Simulation::FloatBits(Envelope.Step));
			Out.U32(Envelope.FramesLeft);
			Out.U32(static_cast<uint32>(Envelope.Stage));
		}
		return Out.Digest();
	}
}

TEST_CASE("The envelope runs its stages as the original's", "[Sound][Cri][AtomEnvelope]")
{
	for (uint32 Index = 0; Index < AtomEnvelopeDigests::Envelope.size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(DigestCase(Index) == AtomEnvelopeDigests::Envelope[Index]);
	}
}
