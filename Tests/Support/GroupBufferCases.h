#pragma once

#include "Foundation/Types.h"
#include "Presentation/DrawTypes.h"
#include "Support/XorShift32.h"

#include <array>

namespace Psypher::Tests
{
	/** The group buffer's cases, value for value in the order the oracle's script draws them. */
	struct FGroupBufferCase
	{
		static constexpr uint32 Seed = 0x47445257;
		static constexpr uint32 Count = 32;
		static constexpr std::array<Presentation::FTextureSize, 3> Sizes = {{{1920, 1080}, {1280, 720}, {800, 448}}};

		std::array<int16, 4> Box{};
		uint8 Alpha = 0;
		int32 Blend = 0;
		float ScreenWidth = 0.0f;
		float ScreenHeight = 0.0f;
		Presentation::FTextureSize Scene;
		Presentation::FTextureSize Buffer;

		explicit FGroupBufferCase(uint32 Index)
		{
			FXorShift32 Rng(Seed + Index * 0x9E3779B9u);
			const int32 Left = static_cast<int32>(Rng.Below(1000)) - 100;
			const int32 Top = static_cast<int32>(Rng.Below(600)) - 100;
			const int32 Right = Left + static_cast<int32>(Rng.Below(1200));
			const int32 Bottom = Top + static_cast<int32>(Rng.Below(800));
			Box = {static_cast<int16>(Left), static_cast<int16>(Top), static_cast<int16>(Right),
				static_cast<int16>(Bottom)};
			Alpha = static_cast<uint8>(Rng.Below(256));
			Blend = static_cast<int32>(Rng.Below(7));
			const Presentation::FTextureSize Screen = Sizes[Rng.Below(3)];
			ScreenWidth = static_cast<float>(Screen.Width);
			ScreenHeight = static_cast<float>(Screen.Height);
			Scene = Sizes[Rng.Below(3)];
			Buffer = Sizes[Rng.Below(3)];
		}
	};
}
