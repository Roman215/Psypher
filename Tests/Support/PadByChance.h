#pragma once

#include "Simulation/Player/PadState.h"
#include "Support/XorShift32.h"

#include <array>
#include <vector>

namespace Psypher::Tests
{
	/** A pad played by chance, frame by frame, as the oracle's scripts draw it: a way held for a while, then another; cross,
	 * square and R1 each pressed briefly or now and then held on, and let go for a while. */
	inline std::vector<FPadState> PadByChance(uint32 Seed, int32 Frames)
	{
		using enum EPadButton;
		static const std::vector<EPadButton> Ways[] = {{}, {}, {Left}, {Right}, {Left}, {Right}, {Up}, {Up}, {Down}, {Down},
			{Up, Left}, {Down, Right}};
		struct FButton
		{
			EPadButton Button;
			uint32 LongestRest;
			bool bHeld = false;
			uint32 Left = 10;
		};
		std::array<FButton, 3> Buttons{{{Cross, 50}, {Square, 30}, {R1, 150}}};
		FXorShift32 Chance(Seed);
		std::vector<FPadState> Out;
		std::size_t Way = 0;
		uint32 WayLeft = 10;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			if (WayLeft == 0)
			{
				Way = Chance.Below(static_cast<uint32>(std::size(Ways)));
				const bool bLong = Chance.Below(3) == 0;
				WayLeft = 2 + Chance.Below(bLong ? 50 : 14);
			}
			--WayLeft;
			FPadState& Pad = Out.emplace_back();
			for (const EPadButton Button : Ways[Way])
			{
				Pad.Hold(Button);
			}
			for (FButton& Button : Buttons)
			{
				if (Button.Left == 0)
				{
					Button.bHeld = !Button.bHeld;
					if (!Button.bHeld)
					{
						Button.Left = 2 + Chance.Below(Button.LongestRest);
					}
					else
					{
						const bool bHeldOn = Chance.Below(4) == 0;
						Button.Left = bHeldOn ? 20 + Chance.Below(40) : 1 + Chance.Below(8);
					}
				}
				--Button.Left;
				Pad.Hold(Button.Button, Button.bHeld);
			}
		}
		return Out;
	}
}
