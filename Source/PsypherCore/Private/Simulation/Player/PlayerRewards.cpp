#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Effects/ItemGetEffect.h"
#include "Simulation/Objects/RefinedObjects.h"

#include "Simulation/Player/PlayerFlags.h"

#include <utility>

// A find that matters is held up for all to see: the stage stands still from the moment she has it until she has shown it.
namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		/** The frames it hangs over her before she waits for it (PLAYER.GOT_IMPORTANTITEM_HOIST_TIME). */
		constexpr std::size_t HoistFrames = 0x189;
		/** Her poses: reaching for it, holding it up, lowering her hand. */
		constexpr int32 ReachPose = 10076, HoistPose = 10077, LowerPose = 10078;
		/** She waits no longer than this for something to hold up. */
		constexpr uint32 LongestWait = 600;
	}

	void FRefinedPlayer::TakeRewardToHoldUp()
	{
		bRewardToHoldUp = true;
		for (const int32 Status : {1, 3, 4, 5, 6, 7})
		{
			if (FAttachedEffect* Effect = FindEffect(StatusNumber::EffectOf(Status)))
			{
				Effect->End();
			}
		}
	}

	void FRefinedPlayer::AwaitHoldingUp()
	{
		if (!bRewardToHoldUp || Action() == PlayerAction::Skill)
		{
			return;
		}
		ObjectFlags[0] |= Object::Sixteen;
		if (HitPoints == 0)
		{
			bRewardToHoldUp = false;
			return;
		}
		PauseObjects();
		if (const std::shared_ptr<FStageEffect> Glow = ThrustGlow.lock())
		{
			Glow->Flags |= StageEffectFlags::Hidden;
		}
	}

	bool FRefinedPlayer::AsksToHoldUp()
	{
		if (!bRewardToHoldUp || RewardsToHoldUp.empty())
		{
			return false;
		}
		bHeldUpInScene = Action() == PlayerAction::InScene;
		Request(PlayerAction::HoldingUpReward);
		return true;
	}

	void FRefinedPlayer::HoldUpRewardAction()
	{
		enum : uint16 { Waiting, Readying, Reaching, Hoisting, Showing, Shown, Finishing };
		if (Sequence.OnEntry(0, true))
		{
			// The camera stays on her as long as the action lasts.
			PutCockpitAway(true);
			FrameForItem();
			ItemFocus.reset();
			BeginHoldingUp();
		}
		PauseObjects();
		switch (Sequence.Steps()[1])
		{
		case Waiting:
			if ((bRewardToHoldUp && !RewardsToHoldUp.empty()) || LongestWait <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Readying);
			}
			return;
		case Readying:
			if (ReadyToHoldUp())
			{
				Sequence.SetStep(1, Reaching);
			}
			return;
		case Reaching:
			if (Sequence.OnEntry(1, true))
			{
				if (!RewardsToHoldUp.empty())
				{
					RewardHeldUp = RewardsToHoldUp.front();
					RewardsToHoldUp.pop_front();
				}
				SetAnimation(ReachPose);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Hoisting);
			}
			return;
		case Hoisting:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(HoistPose);
				RewardShown.reset();
				FItemGetEffect* Icon = RewardHeldUp != 0 ? MakeItemGetEffect(*Objects, false, RewardHeldUp, 0,
					ItemHand().value_or(std::array{0.0f, 0.0f})) : nullptr;
				if (Icon != nullptr)
				{
					Icon->HoldUp();
					RewardShown = Icon->weak_from_this();
				}
			}
			if (static_cast<uint32>(Parameters.Int(HoistFrames)) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Showing);
			}
			return;
		case Showing:
			if (RewardShown.expired())
			{
				Sequence.SetStep(1, Shown);
			}
			return;
		case Shown:
			if (Sequence.OnEntry(1, true))
			{
				if (!RewardsToHoldUp.empty())
				{
					Sequence.SetStep(1, Reaching);
					return;
				}
				SetAnimation(LowerPose);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Finishing);
			}
			return;
		case Finishing:
			if (DoneHoldingUp())
			{
				PutCockpitAway(false);
				bRewardToHoldUp = false;
				if (std::exchange(bHeldUpInScene, false))
				{
					Request(PlayerAction::InScene);
				}
				else
				{
					EndAction(0);
				}
			}
			return;
		default:
			return;
		}
	}
}
