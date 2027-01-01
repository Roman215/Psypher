#include "Simulation/Combat/Buffs.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/PlayerFlags.h"

namespace Psypher
{
	int32 FTimedBlessing::SecondsValue(int32 Kind)
	{
		switch (Kind)
		{
		case 0x16: case 0x19: case 0x1C: case EffectKind::IceWard: case EffectKind::FireWard: case 0x21:
			return 0;
		case 0x12: case EffectKind::StrikePower: case 0x15: case EffectKind::Toughness: case 0x18:
		case EffectKind::Experience: case EffectKind::AirStrikePower:
			return 1;
		case EffectKind::PowQuicken: case EffectKind::Fortune: case EffectKind::IcePower: case EffectKind::Shelter:
			return 2;
		default:
			return -1;
		}
	}

	void FStrikeBuff::CountDown()
	{
		const bool bInTurn = Owner->Objects != nullptr && 0 < Owner->Objects->Screens.Food.Count();
		const bool bWaits = Owner->CombatSettings().MealBlessing == EMealBlessing::Waits && Owner->IsPlayer()
			&& static_cast<const FRefinedPlayer&>(*Owner).Eating();
		if (!bInTurn && !bWaits)
		{
			FAttachedEffect::CountDown();
		}
	}

	void FStrikeBuff::Carried()
	{
		if (Phase != 1)
		{
			HeldAction = Owner->Action();
			Phase = 1;
		}
	}

	void FStrikeBuff::Step()
	{
		CountDownToEnd();
		if (Ended())
		{
			return;
		}
		if (!Owner->IsPlayer())
		{
			End();
			return;
		}
		const FRefinedPlayer& Player = static_cast<const FRefinedPlayer&>(*Owner);
		if (Phase == 1)
		{
			// A combo that starts over, or another action, ends it.
			const int32 Ground = Player.CommandRepeats(PlayerFlags::CommandSlot::GroundAttack);
			const int32 Air = Player.CommandRepeats(PlayerFlags::CommandSlot::AirAttack);
			if (Ground < GroundRepeats || Air < AirRepeats || Player.Action() != HeldAction)
			{
				End();
			}
			GroundRepeats = Ground;
			AirRepeats = Air;
		}
		else if (Player.Attack() != -1)
		{
			// Her first strike: the action it is struck in is the one it holds through.
			HeldAction = Player.Action();
			Phase = 1;
		}
	}
}
