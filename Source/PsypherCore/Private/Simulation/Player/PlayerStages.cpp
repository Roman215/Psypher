#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Interface/ItemPallet.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;

	void FRefinedPlayer::LeaveStage()
	{
		FRefinedObject::LeaveStage();
		StageTargets.clear();
		ReachedDoor = ReachedSwitch = KeptDoor = 0;
		ReachedExit = nullptr;
		ActionFlags = ActionHistory = 0;
		bSwitchPressed = bJumpHeldBack = false;
		Renew();
	}

	void FRefinedPlayer::Renew()
	{
		InvincibleFrames = 0;
		RecountEquipment();
		CountRevives();
		GiveLearnedRise();
	}

	void FRefinedPlayer::LeaveRound(int32 Number, bool bFromHome)
	{
		if (!bFromHome)
		{
			Progress.KeepChestKeys(Number, Inventory);
			Inventory.SetCount(ItemNumber::ChestKey, 0);
		}
		EndBlessingsAndStates();
	}

	void FRefinedPlayer::ComeToRound(int32 Number, bool bAtHome)
	{
		if (!bAtHome)
		{
			Inventory.SetCount(ItemNumber::ChestKey, Progress.ChestKeysOf(Number));
		}
		if (Objects != nullptr)
		{
			Objects->Hints.Clear();
		}
	}

	void FRefinedPlayer::EnteredStage()
	{
		if (FAttachedEffect* Mark = FindEffect(EffectKind::Decoy))
		{
			Mark->End();
		}
		bSkillButtonsHeld = true;
		if (Objects == nullptr)
		{
			return;
		}
		if (Objects->MenuInputs != nullptr)
		{
			Objects->MenuInputs->Suppress(ELogicalInput::Square);
			Objects->MenuInputs->Suppress(ELogicalInput::Talk);
		}
		if (Objects->Settings.StageMode == AtticBooks::LastBattles)
		{
			EndBlessingsAndStates();
		}
	}

	void FRefinedPlayer::EndBlessingsAndStates()
	{
		const bool bCursed = HasEffect(EffectKind::Curse);
		const auto End = [this](int32 First, int32 Last)
		{
			for (int32 Kind = First; Kind <= Last; ++Kind)
			{
				if (FAttachedEffect* Effect = FindEffect(Kind))
				{
					Effect->End();
				}
			}
		};
		constexpr int32 FirstBlessing = 0x10, LastBlessing = 0x3F;
		End(FirstBlessing, LastBlessing);
		End(EffectKind::Burn, EffectKind::Small);
		if (bCursed)
		{
			SetFrogForm(false);
		}
		if (FFoodPallet* Queue = FoodInTurn())
		{
			Queue->PutBack();
			EndFoodInTurn();
		}
	}

	uint16 FRefinedPlayer::FirstAction(bool bFalls) const
	{
		if (bFalls)
		{
			return PlayerAction::Fall;
		}
		return Objects != nullptr && Objects->TownTable() ? PlayerAction::ComingToTable : PlayerAction::Idle;
	}

	void FRefinedPlayer::SetOut(std::array<float, 2> Place, float Way, bool bFalls)
	{
		HitPoints = std::max(1, HitPoints);
		BeginStrikes();
		Body.Motion.Position = Body.Motion.Previous = Place;
		FacingX = Way;
		RaiseRipple();
		Objects->SettleAppearing(*this, Place);
		Request(FirstAction(bFalls));
	}

	void FRefinedPlayer::PlayerDeathAction()
	{
		constexpr uint32 OutOfPlay = 1u << 16;
		ObjectFlags[0] |= Object::NoPush | OutOfPlay;
		SetVelocity({0.0f, 0.0f});
		if (Sequence.Steps()[1] == 0)
		{
			if (DeathSequence(2))
			{
				Sequence.SetStep(1, 1);
			}
			return;
		}
		// She stays felled, the stage being left around her.
		if (Sequence.OnEntry(1, true))
		{
			Objects->PlayerDied();
		}
	}
}
