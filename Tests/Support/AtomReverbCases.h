#pragma once

#include "Foundation/Types.h"
#include "Sound/Cri/AtomReverb.h"
#include "Support/XorShift32.h"

#include <optional>

namespace Psypher::Tests
{
	namespace AtomReverbCaseDetail
	{
		inline float Level(FXorShift32& Random)
		{
			const uint32 Pick = Random.Below(6);
			if (Pick < 3)
			{
				return 0.0f;
			}
			return Pick == 3 ? -10000.0f : static_cast<float>(Random.Below(4001)) - 4000.0f;
		}

		inline float Offset(FXorShift32& Random, uint32 Limit, float From)
		{
			return static_cast<float>(Random.Below(Limit)) + From;
		}
	}

	/**
	 * A reverb's seventeen parameters drawn as the oracle's scripts draw them (each over and past the top of its range,
	 * the six levels 0 half the time, else -10000 or up to -4000), or none (the library's defaults) a quarter of the
	 * time.
	 */
	inline std::optional<Cri::FAtomReverbParameters> DrawReverbParameters(FXorShift32& Random)
	{
		using namespace AtomReverbCaseDetail;
		if (Random.Below(4) == 0)
		{
			return std::nullopt;
		}
		Cri::FAtomReverbParameters P;
		P.Room = Offset(Random, 5001, -4000.0f);
		P.RoomHighFrequency = Offset(Random, 5001, -4000.0f);
		P.DecayTime = static_cast<float>(1 + Random.Below(320)) / 64.0f;
		P.DecayHighFrequencyRatio = static_cast<float>(Random.Below(160)) / 64.0f;
		P.Reflections = Offset(Random, 7001, -5000.0f);
		P.ReflectionsDelay = static_cast<float>(Random.Below(80)) / 256.0f;
		P.Reverb = Offset(Random, 8001, -5000.0f);
		P.ReverbDelay = static_cast<float>(Random.Below(32)) / 256.0f;
		P.Diffusion = static_cast<float>(Random.Below(121));
		P.Density = static_cast<float>(Random.Below(121));
		P.HighFrequencyReference = static_cast<float>(Random.Below(24001));
		P.FrontInput = Level(Random);
		P.BackInput = Level(Random);
		P.CentreInput = Level(Random);
		P.FrontOutput = Level(Random);
		P.BackOutput = Level(Random);
		P.CentreOutput = Level(Random);
		return P;
	}
}
