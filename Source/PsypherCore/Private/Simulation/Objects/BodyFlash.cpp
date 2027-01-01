#include "Simulation/Objects/BodyFlash.h"

#include <algorithm>

namespace Psypher
{
	void FBodyFlashes::CountDown(bool bHeld)
	{
		if (0 < Fading.Frames)
		{
			--Fading.Frames;
		}
		if (!bHeld && 0 < Blinking.Frames)
		{
			--Blinking.Frames;
		}
	}

	FBodyFlashes::FShade FBodyFlashes::ShadeOf(FSpriteColour& Own, bool bBodysOwn)
	{
		FShade Shade;
		bool bFlashes = false;
		const auto Tint = [&Own](float Red, float Green, float Blue)
		{
			Own.R = static_cast<uint8>(static_cast<int32>(Red));
			Own.G = static_cast<uint8>(static_cast<int32>(Green));
			Own.B = static_cast<uint8>(static_cast<int32>(Blue));
		};
		if (0 < Blinking.Frames && Blinking.Colour[3] != 0)
		{
			bFlashes = true;
			const bool bOn = (Blinking.Frames & 2) != 0;
			if (!Blinking.bTints)
			{
				Shade = {bOn ? Blinking.Colour[3] : uint8{0}, Blinking.Colour};
			}
			else if (bOn)
			{
				const float Share = static_cast<float>(Blinking.Colour[3]) / 255.0f;
				Tint(Share * Blinking.Colour[0], Share * Blinking.Colour[1], Share * Blinking.Colour[2]);
			}
			else
			{
				Tint(128.0f, 128.0f, 128.0f);
			}
		}
		if (bBodysOwn && Moment)
		{
			bFlashes = true;
			Shade = {(*Moment)[3], *Moment};
			Moment.reset();
		}
		if (0 < Fading.Frames && Fading.Colour[3] != 0)
		{
			const int32 Cover = Fading.Length != 0 ? Fading.Colour[3] * Fading.Frames / Fading.Length : 0;
			if (!Fading.bTints)
			{
				return {static_cast<uint8>(Cover), Fading.Colour};
			}
			const float Share = static_cast<float>(Cover) * 0.003921569f, White = (1.0f - Share) * 255.0f;
			Tint(White + Share * Fading.Colour[0], White + Share * Fading.Colour[1], White + Share * Fading.Colour[2]);
			return Shade;
		}
		if (!bFlashes && (Fading.bTints || Blinking.bTints))
		{
			// A tinted body comes back toward white, a twentieth of the way a frame, each part of the sum cut to a whole
			// number: so it stops short of it, a little darker than it was.
			constexpr float Unit = 0.003921569f, Kept = 0.95f, Back = 0.050000012f;
			const auto Whiter = [](uint8 Value)
			{
				const int32 Own = static_cast<int32>(static_cast<float>(Value) * Unit * Kept * 255.0f);
				const int32 White = static_cast<int32>(255.0f * Unit * Back * 255.0f);
				return static_cast<uint8>(std::min(Own + White, 255));
			};
			Own.R = Whiter(Own.R);
			Own.G = Whiter(Own.G);
			Own.B = Whiter(Own.B);
		}
		return Shade;
	}
}
