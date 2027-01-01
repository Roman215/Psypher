#include "Sound/TrophyChime.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace Psypher
{
	namespace
	{
		constexpr uint32 Rate = 48000;
		constexpr float Seconds = 1.8f, Loudest = 0.5f;

		struct FNote { float At, Pitch, Level; };
		/** A, the E over it, and the A over that. */
		constexpr std::array<FNote, 3> Notes{{{0.0f, 880.0f, 0.7f}, {0.1f, 1318.51f, 0.8f}, {0.2f, 1760.0f, 1.0f}}};

		/** What a small bell sounds of beside its note: how many times as high, how loud, and how long until it is down to a third. */
		struct FPartial { float Times, Level, Lasts; };
		constexpr std::array<FPartial, 4> Partials{{{1.0f, 1.0f, 0.45f}, {2.0f, 0.35f, 0.25f}, {3.01f, 0.18f, 0.12f}, {5.4f, 0.08f, 0.05f}}};

		float Bell(const FNote& Note, float Time)
		{
			constexpr float Strike = 0.002f;
			float Sum = 0.0f;
			for (const FPartial& Each : Partials)
			{
				Sum += Each.Level * std::exp(-Time / Each.Lasts) * std::sin(2.0f * std::numbers::pi_v<float> * Note.Pitch * Each.Times * Time);
			}
			return Sum * Note.Level * std::min(Time / Strike, 1.0f);
		}

		PlayStation3::FSystemSound Cast()
		{
			PlayStation3::FSystemSound Chime;
			Chime.Rate = Rate;
			Chime.Samples.resize(static_cast<std::size_t>(Seconds * static_cast<float>(Rate)));
			float Peak = 0.0f;
			for (std::size_t At = 0; At < Chime.Samples.size(); ++At)
			{
				const float Time = static_cast<float>(At) / static_cast<float>(Rate);
				for (const FNote& Note : Notes)
				{
					Chime.Samples[At] += Note.At <= Time ? Bell(Note, Time - Note.At) : 0.0f;
				}
				Peak = std::max(Peak, std::abs(Chime.Samples[At]));
			}
			// It ends in silence, whatever still rings.
			const float Length = static_cast<float>(Chime.Samples.size());
			for (std::size_t At = 0; At < Chime.Samples.size(); ++At)
			{
				const float Left = 1.0f - static_cast<float>(At) / Length;
				Chime.Samples[At] *= Loudest / Peak * std::min(Left * 4.0f, 1.0f);
			}
			return Chime;
		}
	}

	std::shared_ptr<const PlayStation3::FSystemSound> PlainTrophyChime()
	{
		static const std::shared_ptr<const PlayStation3::FSystemSound> Made = std::make_shared<const PlayStation3::FSystemSound>(Cast());
		return Made;
	}
}
