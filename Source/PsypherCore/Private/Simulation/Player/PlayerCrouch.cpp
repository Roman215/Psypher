#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Player/PlayerFlags.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		namespace Mask
		{
			constexpr uint32 CrouchingTakes = 0x0A00000C, CrouchedTakes = 0x0E00080C, TurningTakes = 0x0A000008,
				RisingTakes = 0x0E000008, ItemRing = 0x01000000, Leaving = 0xDFFFFFDF, LeavingTurn = 0x9FFFFFDF;
		}
	}

	void FRefinedPlayer::CrouchAction()
	{
		Sequence.OnEntry(0, true);
		const FLogicalInputs& Inputs = *Current->Inputs;
		const auto StandUp = [this] { Sequence.SetStep(1, 3); };
		const auto Turn = [this]
		{
			ClearTriggers();
			Sequence.SetStep(1, 2);
		};
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				// The item in reach (the logic pass's) is taken as she crouches.
				CollectItem(ReachedItem);
				FacingX = HeldDirection(FacingX);
				if ((ActionFlags & Action::CrouchStraight) != 0 || IsCrouchPose())
				{
					Sequence.SetStep(1, 1);
					return;
				}
				SetAnimation(20015);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			ObjectFlags[0] |= Object::Landing;
			if (AskCommands(true, Mask::CrouchingTakes, 0))
			{
				return;
			}
			if (CommandReleased(CommandSlot::Crouch, 2))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
				StandUp();
				return;
			}
			if (TurnAsked(2))
			{
				Turn();
				return;
			}
			if (AskCommands(false, Mask::Leaving, 0))
			{
				StandUp();
			}
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(20016);
			}
			if (Sequence.Steps()[2] == 1)
			{
				ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
				ChangeAnimation(20020);
				if (!Inputs.Held(ELogicalInput::Square))
				{
					Sequence.SetStep(2, 0);
				}
			}
			else if (Sequence.Steps()[2] == 0)
			{
				ChangeAnimation(20016);
				if (!InPlainForm() && MapAnimation(20020) >= 0 && Inputs.Held(ELogicalInput::Square))
				{
					Sequence.SetStep(2, 1);
				}
			}
			if (AskCommands(true, Mask::CrouchedTakes, 0))
			{
				return;
			}
			if (!CommandReleased(CommandSlot::Crouch, 2))
			{
				if (TurnAsked(2))
				{
					Turn();
					return;
				}
				if (AskCommands(false, Mask::ItemRing, 0))
				{
					Commands[CommandSlot::ItemRing].State |= Command::Requested;
					StandUp();
					return;
				}
				if (!AskCommands(false, Mask::Leaving, 0))
				{
					return;
				}
			}
			StandUp();
			return;
		case 2:
			ObjectFlags[0] |= Object::Landing;
			if (Sequence.OnEntry(1, true))
			{
				FacingX = -FacingX;
				SetAnimation(20018);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
				return;
			}
			if (AskCommands(true, Mask::TurningTakes, 0))
			{
				return;
			}
			if (AskCommands(false, Mask::LeavingTurn, 2) || CommandReleased(CommandSlot::Crouch, 0))
			{
				StandUp();
			}
			return;
		case 3:
			ObjectFlags[0] |= Object::Landing;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(20019);
			}
			if (AnimationEnded())
			{
				EndAction(0);
				return;
			}
			// A frog's up attack ready holds back the rest.
			if ((Commands[CommandSlot::ItemRing].State & Command::Requested) != 0
				|| (bFrogForm && CommandReady(CommandSlot::UpAttack, 0)))
			{
				return;
			}
			if (CommandReady(CommandSlot::CrouchAttack, 0))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
				ClearTriggers();
				Request(PlayerAction::Slide);
				return;
			}
			if (AskCommands(true, Mask::RisingTakes, 0) || AskCommands(true, 0xDFFFFFFFu, 2)
				|| !CommandReady(CommandSlot::Crouch, 2))
			{
				return;
			}
			Body.Motion.ContactFlags |= Contact::SkipToMarker;
			ClearTriggers();
			Request(PlayerAction::Crouch);
			return;
		default:
			return;
		}
	}

	void FRefinedPlayer::SlideAttack()
	{
		SetAttack(PoweredUp() ? 0x481 : 0x247);
		const auto Decay = [this]
		{
			Drag = 0.0f;
			const float Kept = 1.0f - SlideFriction();
			VelocityX = std::fabs(VelocityX) > 0.0f ? VelocityX * Kept : (VelocityX < 0.0f ? -0.0f : 0.0f);
		};
		switch (Sequence.Steps()[1])
		{
		case 1:
			Decay();
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(CommandReady(CommandSlot::Crouch, 0) ? 20027 : 20028);
			}
			if (AnimationEnded())
			{
				EndAction(BodySprite.Animation == MapAnimation(20027) ? 1 : 0);
				return;
			}
			if ((Body.Motion.ContactFlags & Contact::StruckMarked) == 0
				&& (Body.Motion.ContactFlags & Contact::StruckDown) == 0)
			{
				if (!AskCommands(true, 1u << 27, 0) && !AskCommands(true, 1u << 4, 2))
				{
					AskCommands(true, 0xFFFFFFFFu, 2);
				}
			}
			else if (AskCommands(true, 0x3Bu, 0))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
			return;
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(IsCrouchAnimation() ? 20025 : 20026);
				Body.Motion.ContactFlags &= ~Contact::Struck;
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
				return;
			}
			if (Sequence.Steps()[2] == 1)
			{
				Decay();
			}
			else if (Sequence.Steps()[2] == 0 && TakeLaunchEvent())
			{
				VelocityX = SlideLaunch() * FacingX;
				Sequence.SetStep(2, Sequence.Steps()[2] + 1);
			}
			if (((Body.Motion.ContactFlags & Contact::StruckMarked) != 0
					|| (Body.Motion.ContactFlags & Contact::StruckDown) != 0)
				&& !AskCommands(true, 1u << 4, 0) && AskCommands(true, 0x2Bu, 0))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
			AskCommands(true, 1u << 27, 0);
			return;
		default:
			return;
		}
	}

	bool FRefinedPlayer::IsCrouchAnimation()
	{
		const int16 Playing = BodySprite.Animation;
		constexpr int32 CrouchAnimations[] = {20015, 20016, 20018, 20019, 20020};
		return std::any_of(std::begin(CrouchAnimations), std::end(CrouchAnimations),
			[&](int32 Request) { return Playing == MapAnimation(Request); });
	}
}
