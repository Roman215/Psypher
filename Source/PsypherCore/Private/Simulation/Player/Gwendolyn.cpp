#include "Simulation/Player/Gwendolyn.h"

#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The frames her crouching thrust's levels take. */
		constexpr std::size_t LevelTimes[] = {531, 532, 533};
	}

	void FGwendolyn::LogicPass()
	{
		GwendolynLogicPass();
		CommonLogicPass();
		DropFeathers();
	}

	void FGwendolyn::Forget(const FRefinedObject& Gone)
	{
		FRefinedPlayer::Forget(Gone);
		std::ranges::replace_if(Feathers, [&Gone](const FRefinedShot* Feather) { return Feather == &Gone; }, nullptr);
	}

	bool FGwendolyn::RunCharacterAction(uint16 Number)
	{
		switch (Number)
		{
		case PlayerAction::GroundAttack: GroundAttack(); return true;
		case PlayerAction::AirAttack: AirAttack(); return true;
		case PlayerAction::ChargedThrust: ChargedThrust(); return true;
		case PlayerAction::RisingSlash: RisingSlash(); return true;
		case PlayerAction::RunningCharge: RunningCharge(); return true;
		case PlayerAction::Dive: DiveAttack(); return true;
		case PlayerAction::Glide: Glide(); return true;
		case PlayerAction::GlideDive: GlideDive(); return true;
		case PlayerAction::GuardCounter: GuardCounter(); return true;
		default: return false;
		}
	}

	int32 FGwendolyn::FirstChargeTime() const { return Parameters.Int(LevelTimes[0]); }

	int32 FGwendolyn::CharacterChargeLevel() const
	{
		if (ChargeTicks < Parameters.Int(LevelTimes[0]))
		{
			return -1;
		}
		if (ChargeTicks < Parameters.Int(LevelTimes[1]))
		{
			return 0;
		}
		return ChargeTicks < Parameters.Int(LevelTimes[2]) ? 1 : 2;
	}
}
