#pragma once

#include "Simulation/Player/RefinedPlayer.h"

#include <array>
#include <vector>

namespace Psypher
{
	/** What she had as she came onto a stage, which a retry gives her back. */
	struct FPlayerRecord
	{
		/** An effect attached to her as it stood, with the sparks a potion's circle still had. */
		struct FEffect
		{
			int32 Kind = 0;
			float Time = 0.0f, TimeMade = 0.0f;
			std::array<float, 3> Values{};
			int8 Grade = 0;
			int32 Sparks = 0;
		};

		int32 Level = 0, Experience = 0, SkillPoints = 0;
		int32 HitPoints = 0, KeptHeal = 0, EatenHitPoints = 0;
		/** Her phozon points and Oswald's powers are recorded whole. */
		int32 PhozonPoints = 0, Stock = 0;
		FPlayerInventory Inventory;
		FInventoryProgress Progress;
		std::array<FBoxInventory, 5> ItemBoxes;
		FRefinedPlayer::FPowerUps PowerUps;
		std::vector<FEffect> Effects;
	};
}
