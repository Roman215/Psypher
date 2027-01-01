#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Objects/RefinedObjects.h"

// Her dealings with a merchant: what she sells out of her bag, and what her haggling spares her.
namespace Psypher
{
	namespace
	{
		/** Her poses: reaching for the ring, holding it, letting it go. */
		constexpr int32 ReachPose = 20051, HoldPose = 20052, LetGoPose = 20053;
		/** Each character's ability that lowers the prices: Gwendolyn's, then every sixteenth. */
		constexpr int32 HagglingAbility = 0x7C, AbilityStride = 16;
	}

	void FRefinedPlayer::SellItems() { Request(PlayerAction::SellingItems); }

	void FRefinedPlayer::LeaveTalk() { Request(PlayerAction::SceneLeaving); }

	float FRefinedPlayer::PriceShare() const
	{
		const FSkillRecord* Record = AbilityRecord(HagglingAbility + Character * AbilityStride);
		return Record != nullptr ? static_cast<float>(Record->Values[0]) * -0.01f + 1.0f : 1.0f;
	}

	void FRefinedPlayer::SellItemsAction()
	{
		enum : uint16 { Reaching, Holding, LettingGo };
		FItemMenu& Menu = Objects->ItemMenu();
		switch (Sequence.Steps()[1])
		{
		case Reaching:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(ReachPose);
				Menu.OpenToSell();
			}
			if (Menu.Reads())
			{
				Sequence.SetStep(1, Holding);
			}
			return;
		case Holding:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(HoldPose);
			}
			if (Menu.State == FItemMenu::EState::SaleOver)
			{
				Menu.Close();
				Sequence.SetStep(1, LettingGo);
			}
			return;
		case LettingGo:
			if (Sequence.OnEntry(1, true))
			{
				Objects->FrameCounter(ECounterView::VendorClose);
				SetAnimation(LetGoPose);
			}
			if (AnimationEnded() && Menu.Step() == ScreenStep::Closed)
			{
				ChangeAnimation(10000);
				Request(PlayerAction::InScene);
			}
			return;
		default:
			return;
		}
	}
}
