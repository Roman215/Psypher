#pragma once

#include "Simulation/GameOptions.h"

namespace Psypher::Presentation
{
	/** What a button of the pad is given to do, by the game's numbers: the order its settings keep them in. */
	enum class EPadAction : uint8
	{
		Attack = 0,
		Jump = 1,
		Skill = 2,
		Guard = 3,
		PowerUp = 4,
		Avoid = 5,
		Absorb = 6,
		Release = 7,
		ItemRing = 8,
		SkillList = 9,
		RoundMap = 10,
	};

	/** Which button does what, as the game's texts name them. */
	struct FButtonLayout
	{
		/** Each action's button by the game's numbers: one of its pad's, or two together, or one held. */
		FButtonCodes Buttons = DefaultButtons;
		/** Cross takes in the menus, and circle cancels. */
		bool bCrossTakes = false;

		int32 Button(EPadAction Action) const { return Buttons[static_cast<std::size_t>(Action)]; }
	};
}
