#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		/** The magnitude limited to Limit, its sign kept. */
		float ClampMagnitude(float Value, float Limit)
		{
			if (std::fabs(Value) <= Limit)
			{
				return Value;
			}
			return Value < 0.0f ? -Limit : Limit;
		}

		namespace Parameter
		{
			constexpr std::size_t WalkAcceleration = 255, WalkSpeed = 256, IdleBeforeVariant = 253;
			constexpr std::size_t RunUpDelay = 310, RunUpSpeed = 311, RunUpAnimation = 312, RunUpLength = 313;
			constexpr std::size_t JumpCarry = 263, JumpAirSpeed = 265, JumpSpeed = 266, AirJumpSpeed = 267;
			constexpr std::size_t RisingGravity = 268, FallingGravity = 269;
		}
	}

	float FRefinedPlayer::MoveAcceleration() const
	{
		return Parameters.Float(Parameter::WalkAcceleration);
	}

	float FRefinedPlayer::MoveTopSpeed() const
	{
		return Parameters.Float(Parameter::WalkSpeed);
	}

	float FRefinedPlayer::JumpCarry() const
	{
		return Parameters.Float(Parameter::JumpCarry);
	}

	float FRefinedPlayer::JumpLift() const
	{
		return Parameters.Float(Grounded() ? Parameter::JumpSpeed : Parameter::AirJumpSpeed);
	}

	float FRefinedPlayer::JumpRiseGravity() const
	{
		return Parameters.Float(Parameter::RisingGravity);
	}

	float FRefinedPlayer::JumpFallGravity() const
	{
		return Parameters.Float(Parameter::FallingGravity);
	}

	bool FRefinedPlayer::RunAction(uint16 Number)
	{
		switch (Number)
		{
		case PlayerAction::Idle: PlayerIdleAction(); break;
		case PlayerAction::Walk: WalkAction(); break;
		case PlayerAction::Jump: JumpAction(); break;
		case PlayerAction::Fall: FallAction(); break;
		case PlayerAction::Crouch: CrouchAction(); break;
		case PlayerAction::Guard: GuardAction(); break;
		case ObjectAction::Flinch:
			FlinchAction();
			if (Action() == ObjectAction::Flinch)
			{
				AskCommands(true, 0xFFFFFFFFu, 2);
			}
			break;
		case ObjectAction::GuardKnockback:
			if (!GuardKnockbackAction())
			{
				AskCommands(true, 0x8000200u, 2);
			}
			break;
		case ObjectAction::Down: DownAction(); break;
		case ObjectAction::GroundSlide: GroundSlideAction(); break;
		case ObjectAction::GetUp: GetUpAction(); break;
		case ObjectAction::Stunned: StunnedAction(); break;
		case ObjectAction::Frozen: FrozenAction(); break;
		case ObjectAction::Held: HeldAction(); break;
		case ObjectAction::HeldFlinch: HeldFlinchAction(); break;
		case ObjectAction::Death: PlayerDeathAction(); break;
		case PlayerAction::Recovery: RecoveryAction(); break;
		case PlayerAction::Dash: DashAction(); break;
		case PlayerAction::Slide: SlideAttack(); break;
		case PlayerAction::Absorb: AbsorbAction(); break;
		case PlayerAction::Skill: SkillAction(); break;
		case PlayerAction::ItemAction: ItemAction(); break;
		case PlayerAction::ItemRing: ItemRingAction(); break;
		case PlayerAction::InScene: AsksToHoldUp(); break;
		case PlayerAction::TalkOpening:
		case PlayerAction::SceneLeaving:
		case PlayerAction::TalkStart:
		case PlayerAction::TalkEnd: ConversationAction(Number); break;
		case PlayerAction::SellingItems: SellItemsAction(); break;
		case PlayerAction::HoldingUpReward: HoldUpRewardAction(); break;
		case PlayerAction::Seated:
		case PlayerAction::ComingToTable:
		case PlayerAction::SittingDown:
		case PlayerAction::Dining:
		case PlayerAction::WalkingOut:
		case PlayerAction::GettingUp: TableAction(Number); break;
		default:
			// In her frog form the frog's moves take the place of her attacks.
			if (!bFrogForm || !RunFrogAction(Number))
			{
				RunCharacterAction(Number);
			}
			break;
		}
		return true;
	}

	void FRefinedPlayer::PlayerIdleAction()
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		const bool bLookUp = Inputs.Held(ELogicalInput::Up);
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			ChangeAnimation(10000);
			if (bLookUp)
			{
				Sequence.SetStep(1, 1);
			}
			// What was laid out to eat is eaten.
			if (Objects != nullptr && Objects->Screens.Food.Count() == 0)
			{
				EndFoodInTurn();
			}
			if (AsksToHoldUp())
			{
				return;
			}
			if (MayPassTime() && static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::IdleBeforeVariant)))
				<= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, PassingTime);
			}
			break;
		case 1:
			switch (Sequence.Steps()[2])
			{
			case 0:
				if (Sequence.OnEntry(2, true))
				{
					SetAnimation(20003);
				}
				if (AnimationEnded())
				{
					Sequence.SetStep(2, 1);
				}
				break;
			case 1:
				ChangeAnimation(20004);
				if (!bLookUp)
				{
					Sequence.SetStep(2, 2);
				}
				break;
			case 2:
				if (Sequence.OnEntry(2, true))
				{
					SetAnimation(20005);
				}
				if (AnimationEnded())
				{
					Sequence.SetStep(1, 0);
				}
				break;
			default:
				break;
			}
			break;
		case PassingTime:
			PassTime(bLookUp);
			break;
		default:
			break;
		}
		if (Sequence.Steps()[1] != PassingTime)
		{
			// Oswald's and the menu's slots before any other, then the attack upward.
			constexpr uint32 OswaldsOwn = 1u << 21, ItemMenu = 1u << CommandSlot::ItemRing,
				Upward = 1u << CommandSlot::UpAttack;
			if ((Character != PlayerCharacter::Oswald || !AskCommands(true, OswaldsOwn, 0)) && !AskCommands(true, ItemMenu, 0)
				&& !AskCommands(true, Upward, 0))
			{
				AskCommands(true, 0xFFFFFFFFu, 0);
			}
		}
	}

	bool FRefinedPlayer::MayPassTime() const
	{
		return !InFrogForm() && !bRewardToHoldUp && !(Objects != nullptr && Objects->BattleDelayed && Objects->FoesAbout())
			&& !CameraTracking.NearbyEnemy && !PoweredUp() && !HasEffect(EffectKind::Small) && !HasEffect(EffectKind::Curse);
	}

	void FRefinedPlayer::PassTime(bool bLookUp)
	{
		if (Sequence.OnEntry(1, true))
		{
			++TimesPassed;
		}
		const auto Played = [this](int32 Pose)
		{
			if (Pose < 0)
			{
				return true;
			}
			if (Sequence.OnEntry(3, true))
			{
				SetAnimation(Pose);
			}
			return AnimationEnded();
		};
		// The pose's keyframes say when a command may break it off: not yet, at once, or by its closing pose.
		constexpr uint32 Unbroken = 1u << 5, Closes = 1u << 6;
		constexpr uint32 Moves = 0x1800000, Attacks = 0x1C00007F;
		switch (Sequence.Steps()[2])
		{
		case 0:
		{
			TimePassing(ETimePassed::Opening, Sequence.OnEntry(3));
			if (Played(TimePassingPose(TimesPassed)))
			{
				Sequence.SetStep(1, 0);
			}
			const bool bAsked = AskCommands(false, 0xFFFFFFFFu, 0) || bRewardToHoldUp;
			if (!AskCommands(true, Moves, 0) && AskCommands(true, Attacks, 0))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
			else if ((BodyEvents.Flags & Unbroken) == 0 && (bLookUp || bAsked))
			{
				Sequence.SetStep(2, (BodyEvents.Flags & Closes) == 0 ? 1 : 2);
			}
			break;
		}
		case 1:
			TimePassing(ETimePassed::BrokenOff, Sequence.OnEntry(3));
			Sequence.SetStep(1, 0);
			break;
		case 2:
			TimePassing(ETimePassed::Closing, Sequence.OnEntry(3));
			if (Played(TimePassedPose(TimesPassed)) || AnimationEnded())
			{
				Sequence.SetStep(1, 0);
			}
			break;
		default:
			break;
		}
	}

	void FRefinedPlayer::WalkAction()
	{
		if (WalkStep())
		{
			EndAction(0);
		}
	}

	bool FRefinedPlayer::WalkStep()
	{
		const float Direction = HeldDirection(FacingX);
		const uint32 RunUpDelay = static_cast<uint32>(Parameters.Float(Parameter::RunUpDelay));
		const float RunUpSpeed = Parameters.Float(Parameter::RunUpSpeed);
		const float RunUpAnimation = Parameters.Float(Parameter::RunUpAnimation);
		const int32 RunUpLength = static_cast<int32>(Parameters.Float(Parameter::RunUpLength));
		const uint32 StepAge = Sequence.Ages()[1];
		if (RunUpDelay <= StepAge)
		{
			const float Elapsed = static_cast<float>(StepAge - RunUpDelay);
			RunScale = std::min(((RunUpSpeed - 1.0f) * Elapsed) / static_cast<float>(RunUpLength) + 1.0f, RunUpSpeed);
			RunAnimationScale = std::min(((RunUpAnimation - 1.0f) * Elapsed) / static_cast<float>(RunUpLength) + 1.0f,
				RunUpAnimation);
		}
		// Her accessories and Cornelius's ability quicken her walk.
		const float WornRate = Inventory.HasBonus(EquipmentBonus::WalkSpeed)
			? EquipmentBonus(EquipmentBonus::WalkSpeed) * 0.01f + 1.0f : 1.0f;
		constexpr int32 CorneliusWalkSkill = 0x7E;
		const FSkillRecord* WalkAbility = AbilityRecord(CorneliusWalkSkill);
		const float AbilityRate = WalkAbility != nullptr ? static_cast<float>(WalkAbility->Values[0]) * 0.01f + 1.0f : 1.0f;
		ObjectFlags[0] |= Object::Walking;
		const auto Accelerate = [&]
		{
			VelocityX = MoveAcceleration() * Direction * SpeedScale * WornRate * AbilityRate + VelocityX;
			VelocityX = ClampMagnitude(VelocityX, MoveTopSpeed() * SpeedScale * WornRate * AbilityRate);
		};
		switch (Sequence.Steps()[1])
		{
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(10005);
				// Stopping from a run on the ground, she skids up dust.
				RaiseStopDust(Sequence.Ages()[0]);
			}
			if (AnimationEnded())
			{
				return true;
			}
			Drag = bWalkStarting ? 0.8f : 0.1f;
			if (!AskCommands(true, 0xBFFFFFFFu, 0) && AskCommands(true, 0x40000000u, 2))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
			return false;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				bWalkStarting = false;
				SetAnimation(10004);
			}
			Accelerate();
			if (CommandReleased(CommandSlot::Walk, 0) || TurnAsked(0))
			{
				break;
			}
			if (AskCommands(true, 0x0C000000u, 0) || AskCommands(true, 0x1800000Cu, 2))
			{
				return false;
			}
			if (!AskCommands(false, 0xBFFFFFFFu, 0) && !CommandReleased(CommandSlot::Walk, 0))
			{
				return false;
			}
			break;
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				bWalkStarting = true;
				if ((Direction > 0.0f && FacingX <= 0.0f) || (Direction < 0.0f && FacingX >= 0.0f))
				{
					FacingX = Direction;
					SetAnimation(10002);
				}
				else
				{
					SetAnimation(10003);
				}
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			Accelerate();
			if (CommandReleased(CommandSlot::Walk, 0) || TurnAsked(0))
			{
				break;
			}
			if (AskCommands(true, 0x0C000000u, 0) || AskCommands(true, 0x1800000Cu, 2))
			{
				return false;
			}
			if (!AskCommands(false, 0xBFFFFFFFu, 2))
			{
				return false;
			}
			break;
		default:
			return false;
		}
		Sequence.SetStep(1, 2);
		return false;
	}

	void FRefinedPlayer::EndAction(int32 Reason)
	{
		// A stand-up asked for during the action takes its place.
		if ((Commands[CommandSlot::ItemRing].State & Command::Requested) != 0)
		{
			Request(PlayerAction::ItemRing);
			return;
		}
		if (Action() == ObjectAction::Death)
		{
			return;
		}
		switch (Reason)
		{
		case 0:
			if (Grounded())
			{
				Request(IsCrouchPose() ? PlayerAction::Crouch : PlayerAction::Idle);
				return;
			}
			break;
		case 1:
			ActionFlags |= Action::CrouchStraight;
			Request(PlayerAction::Crouch);
			return;
		case 2:
			Request((ObjectFlags[0] & Object::OwnMotion) != 0 ? PlayerAction::Idle : PlayerAction::Fall);
			return;
		case 3:
			Request(PlayerAction::Idle);
			return;
		case 4:
			ObjectFlags[1] &= ~Object1::AirAttacking;
			break;
		default:
			return;
		}
		Request(PlayerAction::Fall);
	}

	bool FRefinedPlayer::IsCrouchPose()
	{
		const int16 Playing = BodySprite.Animation;
		if (Playing == -1)
		{
			return false;
		}
		if (IsCrouchPoseOwn())
		{
			return true;
		}
		constexpr int32 CrouchPoses[] = {20023, 20027, 20001, 20009, 20013};
		return std::any_of(std::begin(CrouchPoses), std::end(CrouchPoses),
			[&](int32 Pose) { return Playing == MapAnimation(Pose); });
	}

	void FRefinedPlayer::FallAction()
	{
		if (Land(1, MapAnimation(10019), MapAnimation(10020)))
		{
			EndAction(0);
		}
	}

	void FRefinedPlayer::JumpAction()
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		if (Sequence.OnEntry(0, true) && JumpCount == 0)
		{
			const float Carry = JumpCarry();
			const float Speed = std::fabs(VelocityX);
			JumpSpeed = Speed <= Carry ? Carry : Speed;
		}
		ObjectFlags[0] |= Object::OwnMotion;
		const auto AirDirection = [&]
		{
			if (DirectionOverride != 0.0f)
			{
				return DirectionOverride;
			}
			float Direction = Inputs.Held(ELogicalInput::Left) ? -1.0f : 0.0f;
			if (Inputs.Held(ELogicalInput::Right))
			{
				Direction = 1.0f;
			}
			return Direction;
		};
		const auto AskInAir = [&](uint32 Mask)
		{
			// Cornelius's hop is asked first, and taken leaves the rest unasked.
			if (Character == PlayerCharacter::Cornelius && AskCommands(true, 1u << 10, 4))
			{
				return;
			}
			if (!AskCommands(true, Mask, 2) && 9 < Sequence.Ages()[0])
			{
				AskCommands(true, 0x04000000u, 2);
			}
		};
		switch (Sequence.Steps()[1])
		{
		case 2:
		{
			const int32 Falling = MapAnimation(10018);
			const int32 Landing = MapAnimation(10020);
			if (Land(2, Falling, Landing))
			{
				EndAction(0);
			}
			Gravity = JumpFallGravity();
			break;
		}
		case 1:
			ObjectFlags[0] |= Object::Rising;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(10017);
			}
			if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(1, 2);
			}
			Gravity = JumpRiseGravity();
			if (!Grounded())
			{
				AskInAir(0x9BFFFFFFu);
			}
			break;
		case 0:
			ObjectFlags[0] |= Object::Rising;
			if (!Sequence.OnEntry(1, true))
			{
				Gravity = JumpRiseGravity();
				if (AnimationEnded())
				{
					Sequence.SetStep(1, 1);
				}
				if (!Grounded())
				{
					// Velvet falls from her rise once its window is open and she has begun to fall.
					if (Character == PlayerCharacter::Velvet && CommandWindowOpen()
						&& 0.0f <= Body.Ground.VerticalVelocity)
					{
						Sequence.SetStep(1, 2);
					}
					AskInAir(0x9BFFFF7Fu);
				}
				break;
			}
			Commands[CommandSlot::Jump].State |= Command::Held;
			Current->Inputs->Suppress(ELogicalInput::Jump);
			FacingX = HeldDirection(FacingX);
			Body.Ground.VerticalVelocity = -JumpLift();
			VelocityX = std::fabs(VelocityX) <= JumpSpeed ? (VelocityX < 0.0f ? -JumpSpeed : JumpSpeed) : VelocityX;
			VelocityX = std::min(std::fabs(VelocityX), Parameters.Float(Parameter::JumpAirSpeed)) * AirDirection();
			SetAnimation(10016);
			++JumpCount;
			break;
		default:
			break;
		}
		if (static_cast<uint16>(Sequence.Steps()[1] - 1) > 1 || Grounded())
		{
			return;
		}
		VelocityX = ClampMagnitude(AirDirection() + VelocityX, JumpSpeed);
	}

	bool FRefinedPlayer::Land(uint32 Level, int32 Falling, int32 Landing)
	{
		if (Sequence.OnEntry(Level, false))
		{
			Falling = FallAnimation();
		}
		if (Action() != PlayerAction::Jump)
		{
			// Steered in the air: the facing follows the held direction, the speed gains the walk's acceleration
			// toward it, up to the walk's speed.
			FacingX = HeldDirection(FacingX);
			float Direction = 0.0f;
			if (DirectionOverride != 0.0f)
			{
				Direction = DirectionOverride;
			}
			else
			{
				Direction = Current->Inputs->Held(ELogicalInput::Left) ? -1.0f : 0.0f;
				if (Current->Inputs->Held(ELogicalInput::Right))
				{
					Direction = 1.0f;
				}
			}
			VelocityX = MoveAcceleration() * Direction * SpeedScale + VelocityX;
			VelocityX = ClampMagnitude(VelocityX, MoveTopSpeed() * SpeedScale);
		}
		return LandPhases(Level, Falling, Landing);
	}

	bool FRefinedPlayer::LandPhases(uint32 Level, int32 Falling, int32 Landing)
	{
		ObjectFlags[0] &= ~Object::Floating;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Falling < 0 ? MapAnimation(10000) : Falling);
			}
			if (Grounded())
			{
				Sequence.SetStep(Level, 1);
				return false;
			}
			if (TurnAsked(0))
			{
				FacingX = -FacingX;
				const int32 Turning = MapAnimation(20002);
				if (Turning != -1)
				{
					ChangeAnimation(Turning);
				}
			}
			else
			{
				AskCommands(true, 0xBFFFFFFFu, 0);
			}
			return false;
		case 1:
			return Touchdown(Level + 1, Landing);
		default:
			return false;
		}
	}

	bool FRefinedPlayer::Touchdown(uint32 Level, int32 Landing)
	{
		if (Landing == -1)
		{
			return true;
		}
		ObjectFlags[0] |= Object::Landing;
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			const int32 CrouchLanding = MapAnimation(20001);
			if (CrouchLanding != -1 && CommandReady(CommandSlot::Crouch, 0))
			{
				Landing = MapAnimation(20001);
			}
			SetAnimation(Landing);
			for (const int32 Slot : {7, static_cast<int32>(CommandSlot::Jump), 10})
			{
				FPlayerCommand& Command = Commands[Slot];
				Command.Repeats = Command.Window < 0 ? Command.Window : -1;
			}
		}
		if (AnimationEnded())
		{
			return true;
		}
		AskCommands(true, 0xDFFFFFFFu, 2);
		return false;
	}
}
