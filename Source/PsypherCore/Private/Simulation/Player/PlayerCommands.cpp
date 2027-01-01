#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Items/RewardChest.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"

#include <algorithm>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t GuardNeutralOnly = 388, AirGuardNeutralOnly = 389, FallLimitSpeed = 420;
			/** The frames she is out of play once she gets up. */
			constexpr std::size_t WakeUpInvincible = 0x174;
			/** The frames after a guarded strike in which the guard's counter may follow. */
			constexpr std::size_t CounterWindow = 0xFE;
			/** How near one she may talk to keeps her skills, and one with a part in a scene her jump, from their buttons:
			 * across and down between the bodies. */
			constexpr std::size_t SkillLockAcross = 431, SkillLockDown = 432, JumpLockAcross = 433, JumpLockDown = 434;
		}

		/** The action each slot asks for, and its bit in an action's mask of the commands it allows. */
		struct FCommandRoute
		{
			uint16 Action;
			uint32 Mask;
		};

		FCommandRoute RouteOfSlot(int32 Slot)
		{
			if (Slot < 25)
			{
				return {static_cast<uint16>(100 + Slot), 1u << Slot};
			}
			switch (Slot)
			{
			case CommandSlot::Jump: return {PlayerAction::Jump, 1u << 26};
			case CommandSlot::Dash: return {PlayerAction::Dash, 1u << 27};
			case CommandSlot::Guard: return {PlayerAction::Guard, 1u << 28};
			case CommandSlot::Crouch: return {PlayerAction::Crouch, 1u << 29};
			case CommandSlot::Walk:
			case CommandSlot::Turn: return {PlayerAction::Walk, 1u << 30};
			default: return {0xFFFF, 0};
			}
		}

		/** The slot whose repeats a requested action counts, or -1. */
		int32 SlotOfAction(uint16 Action)
		{
			if (Action >= 100 && Action <= 125)
			{
				return Action - 100;
			}
			switch (Action)
			{
			case PlayerAction::Walk: return CommandSlot::Walk;
			case PlayerAction::Jump: return CommandSlot::Jump;
			case PlayerAction::Crouch: return CommandSlot::Crouch;
			case PlayerAction::Guard: return CommandSlot::Guard;
			case PlayerAction::Dash: return CommandSlot::Dash;
			case 20: return CommandSlot::Turn;
			default: return -1;
			}
		}
	}

	float FRefinedPlayer::HeldDirection(float Fallback) const
	{
		if (DirectionOverride != 0.0f)
		{
			return DirectionOverride;
		}
		float Direction = Fallback;
		if (Current->Inputs->Held(ELogicalInput::Left))
		{
			Direction = -1.0f;
		}
		if (Current->Inputs->Held(ELogicalInput::Right))
		{
			Direction = 1.0f;
		}
		return Direction;
	}

	bool FRefinedPlayer::StageInPlay() const
	{
		return Current->bStageInPlay && (Objects == nullptr || Objects->Playing);
	}

	void FRefinedPlayer::Recognize(int32 Slot)
	{
		// A frog, she reads the commands as every character does, but for a plain form's, which reads as few.
		if ((!bFrogForm || InPlainForm()) && RecognizeOwnCommand(Slot))
		{
			return;
		}
		RecognizeCommon(Slot);
	}

	void FRefinedPlayer::RecognizeCommon(int32 Slot)
	{
		if (static_cast<uint16>(Action() - 23) < 6)
		{
			return;
		}
		const FLogicalInputs& Inputs = *Current->Inputs;
		using enum ELogicalInput;
		// Knocked down, only her recovery is read: in the air, R1 pressed or jump held rights her, unless she is stunned,
		// frozen solid or bound; on a stage flown through, a down of more than 60 frames rights her by itself.
		if (Action() == ObjectAction::Down || Slot == CommandSlot::Recovery)
		{
			if (Action() != ObjectAction::Down || Slot != CommandSlot::Recovery || Grounded())
			{
				return;
			}
			const bool bAsked = Inputs.Pressed(Dash) || Inputs.Held(Jump);
			constexpr uint32 RightedAfter = 60;
			if (Objects != nullptr && Objects->Flown() && RightedAfter < Sequence.Ages()[0])
			{
				Commands[Slot].State |= Command::Triggered;
				return;
			}
			if (HasEffect(EffectKind::Stun) || 1 < FreezeLevel() || HasEffect(EffectKind::Bound))
			{
				return;
			}
			if (bAsked)
			{
				Commands[Slot].State |= Command::Triggered;
			}
			return;
		}
		bool bTriggered = false;
		switch (Slot)
		{
		case CommandSlot::GroundAttack:
			if (!Grounded() || Inputs.Held(Down))
			{
				return;
			}
			bTriggered = Inputs.Held(Tap);
			break;
		case CommandSlot::AirAttack:
			if (Grounded())
			{
				return;
			}
			bTriggered = Inputs.Held(Tap);
			break;
		case CommandSlot::CrouchAttack:
			if (0 < SlideRefused || !Grounded() || Sector() != EInputSector::Down || ChargeLevel() != -1)
			{
				return;
			}
			bTriggered = Inputs.Released(DownSquare);
			break;
		case CommandSlot::ChargedCrouchAttack:
			// Charged to a level, down and square let go with down still held.
			if (!Grounded() || Sector() != EInputSector::Down || ChargeLevel() < 0)
			{
				return;
			}
			bTriggered = Inputs.Up(DownSquare);
			break;
		case CommandSlot::UpAttack:
			// Up and square; in a combo, up and its tap too (a frog, up and its tap at any time).
			if (bFrogForm)
			{
				bTriggered = Sector() == EInputSector::Up && (Inputs.Held(Square) || Inputs.Held(Tap));
				break;
			}
			bTriggered = Sector() == EInputSector::Up && (Inputs.Held(Square)
				|| ((Action() & 0xFFFE) == PlayerAction::GroundAttack && Inputs.Held(Tap)));
			break;
		case CommandSlot::SideAttack:
		{
			// Square held long with a direction across and none up or down; turning in a guard, the direction held
			// longer than square.
			const int32 Pressing = Inputs.HeldTicks(Square);
			const int32 Across = Inputs.HeldTicks(Inputs.LongerHeld(Left, Right));
			const int32 Vertical = Inputs.HeldTicks(Inputs.LongerHeld(Up, Down));
			Commands[Slot].State &= ~Command::Triggered;
			if (0 < Vertical || (0 < CounterWindow && Grounded()))
			{
				return;
			}
			bool bTurning = false;
			if (Parameters.Float(Parameter::GuardNeutralOnly) == 0.0f)
			{
				float Way = DirectionOverride;
				if (Way == 0.0f)
				{
					Way = FacingX;
					if (Inputs.Held(Left))
					{
						Way = -1.0f;
					}
					if (Inputs.Held(Right))
					{
						Way = 1.0f;
					}
				}
				bTurning = Way != FacingX && (Body.Motion.ContactFlags & Contact::Struck) == 0
					&& static_cast<uint16>(Action() - ObjectAction::Guard) < 2;
			}
			if ((bTurning && Across <= Pressing) || Pressing < 13 || Across < 1)
			{
				return;
			}
			const EInputSector Held = Sector();
			bTriggered = Held == EInputSector::Right || Held == EInputSector::Left;
			break;
		}
		case CommandSlot::DiveAttack:
			// A frog neither dives nor glides, absorbs nor takes a skill.
			if (bFrogForm || Grounded() || Sector() != EInputSector::Down || !Inputs.Held(Down))
			{
				return;
			}
			bTriggered = Inputs.Held(Square);
			break;
		case CommandSlot::Glide:
		{
			// In the air: its own input, or jump held again after the double jump; never with down alone held.
			if (bFrogForm || Grounded())
			{
				return;
			}
			const FPlayerCommand& Jumps = Commands[CommandSlot::Jump];
			const int32 Window = (Jumps.State & Command::Unlimited) != 0 ? 100000 : Jumps.Window;
			const bool bJumped = Jumps.Repeats == Window - 1 && Inputs.Held(Jump);
			if (!(Inputs.Held(ELogicalInput::Glide) || bJumped) || Inputs.Held(DownOnly))
			{
				return;
			}
			Current->Inputs->Suppress(Jump);
			bTriggered = true;
			break;
		}
		case CommandSlot::Absorb:
			if (bFrogForm || !Grounded())
			{
				return;
			}
			bTriggered = Inputs.Held(Absorb) || Inputs.Held(AbsorbOther);
			break;
		case CommandSlot::ItemRing:
			// On the ground, not Oswald in his berserk (but shrunk): triangle opens the item menu; the interaction's button
			// with up held the keys', at a door or a chest alone.
			if (Character == PlayerCharacter::Alice || !Grounded()
				|| (Character == PlayerCharacter::Oswald && PoweredUp() && !HasEffect(EffectKind::Small)))
			{
				return;
			}
			if (!HasEffect(EffectKind::Small) && Inputs.Pressed(Interact) && Inputs.Held(Up))
			{
				if (ReachedDoor == 0 && (ReachedBody == nullptr || ReachedBody->ObjectType != FRewardChest::Type))
				{
					return;
				}
				RingAsked = KeyScreen;
				bTriggered = true;
				break;
			}
			bTriggered = Inputs.Pressed(Triangle);
			if (bTriggered && !HasEffect(EffectKind::Small))
			{
				RingAsked = RingScreen;
			}
			break;
		case CommandSlot::Jump:
			// She stays on the ground beside a talk or up to a door, and the button that worked a switch is let go before it jumps.
			if (bJumpHeldBack || ButtonTaken(Parameter::JumpLockAcross, Parameter::JumpLockDown, true))
			{
				Commands[Slot].State |= Command::Held;
				Current->Inputs->Suppress(Jump);
				return;
			}
			if (Body.Ground.FallStartY == -100000.0f && (ObjectFlags[0] & Object::NearFallStart) == 0)
			{
				bTriggered = Inputs.Held(Jump);
				break;
			}
			if (Inputs.Held(Down))
			{
				return;
			}
			bTriggered = Inputs.Held(Jump);
			break;
		case CommandSlot::Dash:
		{
			Commands[CommandSlot::Dash].State &= ~Command::Held;
			const int32 Held = Inputs.HeldTicks(Inputs.LongerHeld(Left, Right));
			const int32 Released = Inputs.ReleasedTicks(Inputs.RecentlyReleased(Left, Right));
			bTriggered = Held == 0 && Grounded() ? Inputs.Held(DashTap) && Released > 4 : Inputs.Pressed(Dash);
			break;
		}
		case CommandSlot::Guard:
		{
			const ELogicalInput Input = (Action() & 0xFFFE) == PlayerAction::GroundAttack ? Charge : Guard;
			const int32 Vertical = Inputs.HeldTicks(Inputs.LongerHeld(Up, Down));
			const int32 Horizontal = Inputs.HeldTicks(Inputs.LongerHeld(Left, Right));
			const int32 Pressing = Inputs.HeldTicks(Input);
			if (Parameters.Float(Parameter::GuardNeutralOnly) != 0.0f)
			{
				if (Horizontal != 0 || Vertical != 0)
				{
					return;
				}
			}
			else
			{
				if (Parameters.Float(Parameter::AirGuardNeutralOnly) != 0.0f && 0 < Horizontal && !Grounded())
				{
					return;
				}
				if (Vertical != 0 || Pressing <= Horizontal)
				{
					return;
				}
			}
			bTriggered = Inputs.Held(Input);
			break;
		}
		case CommandSlot::Crouch:
			if (!Grounded())
			{
				return;
			}
			bTriggered = Inputs.Held(Down);
			break;
		case CommandSlot::Walk:
			// The skill's shortcut takes precedence.
			if (!Grounded() || (!Inputs.Held(Left) && !Inputs.Held(Right)) || Inputs.Held(Down)
				|| (Commands[CommandSlot::Skill].State & Command::Triggered) != 0)
			{
				return;
			}
			bTriggered = true;
			break;
		case CommandSlot::Skill:
		{
			// No skill in the conversations, the item ring's and the scenes' actions.
			const uint16 Now = Action();
			if ((static_cast<uint16>(Now - 90) < 44 && ((0xFF00000001Full >> (Now - 90)) & 1u) != 0)
				|| static_cast<uint16>(Now - 129) < 6 || bFrogForm)
			{
				return;
			}
			// Nor in a stage joined to her home, beside one she may talk to or up to a door.
			if ((Objects != nullptr && Objects->Exits != nullptr && Objects->Exits->MapStage().bJoinsHome)
				|| ButtonTaken(Parameter::SkillLockAcross, Parameter::SkillLockDown, false))
			{
				return;
			}
			// A skill's buttons must be let go before another (unless the item ring holds them), which ends her marks.
			if (bSkillButtonsHeld)
			{
				for (std::weak_ptr<FStageEffect>* Mark : {&PowerMark, &PointsMark})
				{
					if (const std::shared_ptr<FStageEffect> Shown = Mark->lock())
					{
						Shown->End();
					}
					Mark->reset();
				}
			}
			if (bSkillButtonsHeld && static_cast<uint16>(Now - 123) > 1)
			{
				if (Inputs.Held(Talk) || Inputs.Held(Square))
				{
					return;
				}
				bSkillButtonsHeld = false;
			}
			if (bJumpHeldBack && !Inputs.Held(Jump))
			{
				bJumpHeldBack = false;
			}
			float Facing = 0.0f;
			HeldSkill = HeldShortcut(Facing);
			HeldSkillFacing = Facing;
			if (HeldSkill == -1)
			{
				return;
			}
			int32 Lacks = 0;
			if (!SkillUsable(HeldSkill, nullptr, &Lacks))
			{
				// What she lacks is shown over her; any other refusal puts both marks away.
				if (Lacks == 0)
				{
					FadeMark(PowerMark);
					FadeMark(PointsMark);
				}
				else if (!bSkillButtonsHeld)
				{
					Refuse(Lacks == LacksPoints ? PointsMark : PowerMark, Lacks);
				}
				return;
			}
			DirectionOverride = HeldSkillFacing;
			bTriggered = true;
			break;
		}
		case CommandSlot::Turn:
			bTriggered = (FacingX < 0.0f && Inputs.Held(Right)) || (FacingX > 0.0f && Inputs.Held(Left));
			break;
		default:
			return;
		}
		if (bTriggered)
		{
			Commands[Slot].State |= Command::Triggered;
		}
	}

	bool FRefinedPlayer::CommandReady(int32 Slot, uint32 Mode)
	{
		FPlayerCommand& Command = Commands[Slot];
		if (bRewardToHoldUp || Command.Countdown > 0)
		{
			return false;
		}
		if ((Command.State & Command::Manual) == 0 && (Slot == CommandSlot::Walk || StageInPlay()))
		{
			Recognize(Slot);
		}
		if ((Mode & 4) == 0)
		{
			// A frog, the frog's window, limited or not.
			const bool bUnlimited = !bFrogForm && (Command.State & Command::Unlimited) != 0;
			const int32 Window = bFrogForm ? Command.FrogWindow : Command.Window;
			if (bUnlimited || Window != -1)
			{
				const int32 Limit = bUnlimited ? 100000 : Window;
				if (Limit - 1 <= Command.Repeats)
				{
					Command.State &= ~Command::Triggered;
				}
			}
		}
		if ((Command.State & Command::Triggered) == 0)
		{
			Command.State &= ~Command::Held;
		}
		if ((Mode & 2) != 0 && !CommandWindowOpen())
		{
			return false;
		}
		return (Command.State & Command::Held) == 0 && (Command.State & Command::Triggered) != 0;
	}

	bool FRefinedPlayer::CommandReleased(int32 Slot, uint32 Mode)
	{
		FPlayerCommand& Command = Commands[Slot];
		Command.State &= ~Command::Triggered;
		if (Slot == CommandSlot::Walk || StageInPlay())
		{
			Recognize(Slot);
		}
		if ((Command.State & Command::Triggered) == 0)
		{
			Command.State &= ~Command::Held;
		}
		if ((Mode & 2) != 0 && !CommandWindowOpen())
		{
			return false;
		}
		return (Command.State & Command::Held) != 0 || (Command.State & Command::Triggered) == 0;
	}

	bool FRefinedPlayer::AskCommands(bool bTake, uint32 Mask, uint32 Mode)
	{
		int32 Best = -1;
		int32 BestPriority = 100000;
		for (int32 Slot = 0; Slot < static_cast<int32>(Commands.size()); ++Slot)
		{
			if (Slot == CommandSlot::Skill)
			{
				continue;
			}
			const FCommandRoute Route = RouteOfSlot(Slot);
			if ((Mask & Route.Mask) == 0)
			{
				continue;
			}
			FPlayerCommand& Command = Commands[Slot];
			Command.State |= Command::Allowed;
			Command.Mode = Mode;
			if (CommandReady(Slot, Mode))
			{
				if (Command.TriggeredFor < BestPriority)
				{
					Best = Route.Action;
				}
				if (Command.TriggeredFor <= BestPriority)
				{
					BestPriority = Command.TriggeredFor;
				}
			}
		}
		if (Best == -1 || !bTake)
		{
			return Best != -1;
		}
		ClearTriggers();
		Request(static_cast<uint16>(Best));
		return true;
	}

	void FRefinedPlayer::ReadCommandsUnderPause()
	{
		int32 Best = -1;
		int32 BestPriority = 100000;
		uint32 BestMode = 0;
		for (int32 Slot = 0; Slot < static_cast<int32>(Commands.size()); ++Slot)
		{
			// Not the absorb, the item ring or the stand-up; the skill always, the others the actions last allowed.
			if (static_cast<uint32>(Slot - CommandSlot::Absorb) <= 2u)
			{
				continue;
			}
			FPlayerCommand& Command = Commands[Slot];
			if (Slot != CommandSlot::Skill && (Command.State & Command::Allowed) == 0)
			{
				continue;
			}
			if (Slot != CommandSlot::Walk && !StageInPlay())
			{
				continue;
			}
			Recognize(Slot);
			if (CommandReady(Slot, Command.Mode))
			{
				if (Command.TriggeredFor < BestPriority)
				{
					BestMode = Command.Mode;
					Best = Slot;
				}
				BestPriority = std::min(BestPriority, Command.TriggeredFor);
			}
		}
		if (Best != -1 && BestPriority < Buffered.Priority)
		{
			Buffered = {Best, BestPriority, BestMode, HeldSkill};
		}
	}

	void FRefinedPlayer::TakeBufferedCommand()
	{
		if (LogicHeld() || HitPoints == 0)
		{
			return;
		}
		if (Buffered.Slot == CommandSlot::Dash)
		{
			HeldSkill = Buffered.HeldSkill;
			ClearTriggers();
			Request(PlayerAction::Dash);
			Sequence.SetStep(1, 0);
		}
		Buffered.Slot = -1;
		Buffered.Priority = 100000;
	}

	void FRefinedPlayer::ClearTriggers()
	{
		for (FPlayerCommand& Command : Commands)
		{
			Command.State &= ~Command::Triggered;
		}
	}

	bool FRefinedPlayer::TurnAsked(uint32 Mode)
	{
		Commands[CommandSlot::Turn].State &= ~Command::Triggered;
		return CommandReady(CommandSlot::Turn, Mode);
	}

	void FRefinedPlayer::Request(uint16 Next)
	{
		KeptDoor = 0;
		if (bFinishingArt)
		{
			bFinishingArt = false;
			SceneView.reset();
		}
		bUncarried = false;
		if (Next != PlayerAction::Skill)
		{
			DirectionOverride = 0.0f;
		}
		// A skill moves her body itself, and its first animation starts from its beginning.
		else
		{
			ObjectFlags[0] |= Object::OwnMotion;
			Body.Motion.ContactFlags &= ~Contact::SkipToMarker;
			CountSkill();
		}
		if (Action() == PlayerAction::Skill && Next != PlayerAction::Skill)
		{
			UsedSkill = -1;
		}
		if (Action() == PlayerAction::HoldingUpReward)
		{
			bRewardToHoldUp = false;
		}
		// Whatever turned her body is let go.
		DrawTurn = 0.0f;
		// The thrust keeps the level its charge reached, and its charge starts over.
		if (Next == PlayerAction::ChargedThrust)
		{
			ThrustLevel = ChargeLevel();
			ChargeTicks = 0;
		}
		// Leaving the item action, the item in her hand ends; struck (a flinch or a down), she uses it at once instead.
		if (Action() == PlayerAction::ItemAction && (static_cast<uint16>(Next - ObjectAction::Flinch) > 1 || !QuickUseItem()))
		{
			EndItemInHand();
		}
		// Getting up, she is out of play a while; a guarded strike opens the window for a counter, toward its side.
		if (Next == ObjectAction::GetUp)
		{
			InvincibleFrames = Parameters.Int(Parameter::WakeUpInvincible);
		}
		else if (Next == ObjectAction::GuardKnockback)
		{
			CounterWindow = static_cast<int32>(Parameters.Float(Parameter::CounterWindow));
			CounterSide = FacingX <= 0.0f ? -1 : 1;
		}
		const int32 RequestedSlot = SlotOfAction(Next);
		if (RequestedSlot >= 0)
		{
			Commands[RequestedSlot].State &= ~Command::Requested;
		}
		AbsorbReach = 0;
		// Leaving any action but the absorb (which keeps her registration itself), she draws phozons in while alive.
		if (Action() != PlayerAction::Absorb && Objects != nullptr)
		{
			if (HitPoints != 0)
			{
				Objects->Phozons().AddAbsorber(*this);
			}
			else
			{
				Objects->Phozons().RemoveAbsorber(*this);
			}
		}
		bool bKeepRun = false;
		if (Next == PlayerAction::Fall)
		{
			VelocityX = std::clamp(VelocityX, -Parameters.Float(Parameter::FallLimitSpeed),
				Parameters.Float(Parameter::FallLimitSpeed));
			bKeepRun = true;
		}
		// Any action but the walk, the run and a fall lets the run's quickening go, and plays at its plain rate from this
		// frame (an action that set its own, as the reload does, plays it only while it runs).
		if (static_cast<uint16>(Next - PlayerAction::Walk) > 1 && !bKeepRun)
		{
			RunScale = RunAnimationScale = 1.0f;
			SpeedScale = 1.0f;
			AnimationRate = RunAnimationScale;
		}
		// The slide's and the charged thrust's triggers outlast a crouch's request; every other is let go.
		const uint32 SlideTriggered = Commands[CommandSlot::CrouchAttack].State & Command::Triggered;
		const uint32 ThrustTriggered = Commands[CommandSlot::ChargedCrouchAttack].State & Command::Triggered;
		ClearTriggers();
		if (Next != PlayerAction::Dash)
		{
			if (Next == PlayerAction::Crouch)
			{
				Commands[CommandSlot::CrouchAttack].State |= SlideTriggered;
				Commands[CommandSlot::ChargedCrouchAttack].State |= ThrustTriggered;
			}
			Commands[CommandSlot::Dash].State &= ~Command::Held;
		}
		// Each slot's repeats start over, unless it is the one requested, or (the jump, and slots last asked for in
		// the air) the player is off the ground.
		for (int32 Slot = 0; Slot < static_cast<int32>(Commands.size()); ++Slot)
		{
			FPlayerCommand& Command = Commands[Slot];
			bool bReset = false;
			const bool bAirborneRule = Slot == 7 || Slot == CommandSlot::Jump
				|| (Slot == 5 && Action() != PlayerAction::Fall && Action() != 105)
				|| (Slot != 1 && Slot != 4 && Slot != 5 && (Command.State & Command::Airborne) != 0);
			if (bAirborneRule)
			{
				bReset = Grounded();
			}
			else if (Slot != 4 && Slot != 5)
			{
				bReset = RequestedSlot != Slot;
			}
			if (bReset)
			{
				Command.Repeats = std::min(Command.Window, -1);
			}
		}
		if (Grounded())
		{
			FPlayerCommand& Jump = Commands[CommandSlot::Jump];
			Jump.Repeats = std::min(Jump.Window, -1);
		}
		const int32 CountedSlot = Next == 20 ? CommandSlot::Turn : RequestedSlot;
		if (CountedSlot >= 0)
		{
			FPlayerCommand& Command = Commands[CountedSlot];
			Command.Repeats = std::min(Command.Repeats + 1, Command.Window);
			if (Grounded())
			{
				Command.State &= ~Command::Airborne;
			}
			else
			{
				Command.State |= Command::Airborne;
			}
		}
		ObjectRequest(Next);
		// Each action may pay a dodge's measure once, and lets the gauge recover again.
		Gauge.bDodgeArmed = true;
		bGaugeHalted = false;
	}
}
