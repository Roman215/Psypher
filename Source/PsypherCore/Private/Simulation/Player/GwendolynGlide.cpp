#include "Simulation/Player/Gwendolyn.h"

#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"

#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;

	namespace
	{
		namespace Parameter
		{
			/** The glide: its frames at most, its top speeds setting off and gliding, its push a frame, the share of its
			 * speed it keeps turning and rising, and its rise. */
			constexpr std::size_t GlideFrames = 524, GlideStartSpeed = 525, GlideSpeed = 526, GlidePush = 527,
				GlideTurnKeep = 528, GlideRiseKeep = 529, GlideRise = 530;
			/** The dive out of the glide's slide where it lands. */
			constexpr std::size_t GlideDiveFriction = 273;
		}

		/** Her skills this family reads: the glide's speed, the guard's counter, and the counter's stronger strike. */
		constexpr int32 GlideSkill = 0x6E, CounterSkill = 0x75, StrongCounterSkill = 0x77;
		/** The dive's speed each way, down its slant. */
		constexpr float GlideDiveSpeed = 28.28428f;
	}

	bool FRefinedPlayer::HasSkill(int32 Skill) const
	{
		// Her character's own skills only.
		if (!Skills::IsCharacterSkill(Character, Skill))
		{
			return false;
		}
		return Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)] != 0;
	}

	float FGwendolyn::GlideRate() const
	{
		const FSkillRecord* Record = HasSkill(GlideSkill) ? AbilityRecord(GlideSkill) : nullptr;
		return Record != nullptr ? static_cast<float>(Record->Values[0]) * 0.01f + 1.0f : 1.0f;
	}

	void FGwendolyn::Glide()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NearFallStart;
		const float Rate = GlideRate();
		float Start = Parameters.Float(Parameter::GlideStartSpeed);
		float Top = Parameters.Float(Parameter::GlideSpeed);
		const float Facing = FacingX;
		const float Push = Parameters.Float(Parameter::GlidePush);
		FLogicalInputs& Inputs = *Current->Inputs;
		// Down, its time out, or a find to hold up, ends it.
		bool bEnds = Inputs.Held(ELogicalInput::Down) || HoldsUpReward();
		if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::GlideFrames))) <= Sequence.Ages()[0])
		{
			bEnds = true;
		}
		if (3 < Sequence.Steps()[1])
		{
			return;
		}
		Top = Rate * Top;
		const float Drift = Rate * Push * Facing;
		const uint32 Walls = Contact::WallLeft | Contact::WallRight;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				Start = Start * Rate;
				Inputs.Suppress(ELogicalInput::Glide);
				Inputs.Suppress(ELogicalInput::Jump);
				Commands[CommandSlot::Glide].State |= Command::Held;
				FacingX = HeldDirection(FacingX);
				SetAnimation(27);
				VelocityX = ClampMagnitude(VelocityX, Start);
				Body.Ground.VerticalVelocity = -3.0f;
			}
			// A negative zero keeps its sign before it is turned her way, so a still glide's zero flips each frame.
			VelocityX = Simulation::ComparedMagnitude(VelocityX) * FacingX;
			Gravity = 0.1f;
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
				return;
			}
			if (Grounded())
			{
				Sequence.SetStep(1, 3);
				return;
			}
			if (bEnds)
			{
				EndAction(0);
				return;
			}
			AskCommands(true, 0xC000110u, 0);
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				Body.Ground.VerticalVelocity = Body.Ground.VerticalVelocity < 0.0f ? -0.0f : 0.0f;
				SetAnimation(28);
			}
			VelocityX = ClampMagnitude(Drift + VelocityX, Top);
			Gravity = 0.005f;
			if (Sequence.Steps()[2] == 1)
			{
				if (Sequence.OnEntry(2, true))
				{
					FacingX = -FacingX;
					SetAnimation(29);
				}
				VelocityX = Keep(VelocityX, Parameters.Float(Parameter::GlideTurnKeep));
				if (AnimationEnded())
				{
					Sequence.SetStep(2, 0);
				}
				Sequence.StopRepeating = true;
			}
			else if (Sequence.Steps()[2] == 0)
			{
				if (TurnAsked(2))
				{
					Sequence.SetStep(2, 1);
				}
				else if (Inputs.Held(ELogicalInput::Up))
				{
					Sequence.SetStep(1, 2);
				}
			}
			break;
		case 2:
			// Up held, she rises a little, turning as she is asked to.
			VelocityX = ClampMagnitude(Drift + VelocityX, Top);
			Gravity = 0.0f;
			Body.Ground.VerticalVelocity = Parameters.Float(Parameter::GlideRise);
			VelocityX = Keep(VelocityX, Parameters.Float(Parameter::GlideRiseKeep));
			switch (Sequence.Steps()[2])
			{
			case 0:
				ChangeAnimation(33);
				if (AnimationEnded())
				{
					Sequence.SetStep(2, 1);
				}
				break;
			case 1:
				ChangeAnimation(34);
				if (!Inputs.Held(ELogicalInput::Up))
				{
					Sequence.SetStep(2, 2);
				}
				else if (!bEnds && (Body.Motion.ContactFlags & Walls) == 0 && !AskCommands(false, 0x4000000u, 6))
				{
					if (TurnAsked(0))
					{
						Sequence.SetStep(2, 3);
					}
				}
				else
				{
					Sequence.SetStep(2, 4);
				}
				break;
			case 2:
				ChangeAnimation(36);
				if (AnimationEnded())
				{
					Sequence.SetStep(1, 1);
				}
				break;
			case 3:
				if (Sequence.OnEntry(2, true))
				{
					FacingX = -FacingX;
					SetAnimation(35);
				}
				VelocityX = Keep(VelocityX, Parameters.Float(Parameter::GlideTurnKeep));
				if (AnimationEnded())
				{
					Sequence.SetStep(2, 1);
				}
				break;
			case 4:
				ChangeAnimation(37);
				if (AnimationEnded())
				{
					EndAction(0);
				}
				break;
			default:
				break;
			}
			break;
		case 3:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(10020);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
		// Gliding on: landing ends it; down, its time, a wall or a jump drop her into a fall.
		if (Grounded())
		{
			Sequence.SetStep(1, 3);
			return;
		}
		if (bEnds || (Body.Motion.ContactFlags & Walls) != 0 || AskCommands(false, 0x4000000u, 6))
		{
			Request(PlayerAction::Fall);
			return;
		}
		AskCommands(true, 0x8000110u, 0);
	}

	void FGwendolyn::GlideDive()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		SetAttack(0x257);
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				Commands[CommandSlot::CrouchAttack].State |= Command::Held;
				Commands[CommandSlot::SideAttack].State |= Command::Held;
				SetAnimation(141);
				Body.Ground.VerticalVelocity = -5.0f;
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			FacingX = HeldDirection(FacingX);
			VelocityX = Simulation::ComparedMagnitude(VelocityX) * FacingX;
			VelocityX = Keep(VelocityX, 0.9f);
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(142);
			}
			VelocityX = FacingX * GlideDiveSpeed;
			Body.Ground.VerticalVelocity = GlideDiveSpeed;
			break;
		case 3:
			// Landed, she slides on, trailing strikes along the ground.
			if ((Sequence.Ages()[1] & 3) == 0)
			{
				LaunchShot(GlideDiveTrailShot, Body.Motion.Position, {FacingX, 0.0f});
			}
			if (Sequence.OnEntry(2, true))
			{
				SetAnimation(145);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			Drag = Parameters.Float(Parameter::GlideDiveFriction);
			return;
		default:
			return;
		}
		Gravity = 0.0f;
		if (Grounded())
		{
			Sequence.SetStep(1, 3);
		}
	}

	void FGwendolyn::GuardCounter()
	{
		// Out of play as she counters.
		ObjectFlags[0] |= Object::OwnMotion | Object::Sixteen;
		SetAttack(HasSkill(StrongCounterSkill) ? 0x25A : 0x259);
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			FacingX = HeldDirection(FacingX);
			Commands[9].State |= Command::Held;
			SetAnimation(52);
		}
		if (Sequence.Steps()[2] == 1)
		{
			Drag = 0.0f;
			VelocityX = TowardZero(VelocityX, 0.3f);
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		}
		if (Sequence.Steps()[2] != 0 || !TakeLaunchEvent())
		{
			return;
		}
		VelocityX = ClampMagnitude(FacingX * 20.0f + VelocityX, 50.0f);
		Sequence.SetStep(2, 1);
	}

	bool FGwendolyn::RecognizeOwnCommand(int32 Slot)
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		using enum ELogicalInput;
		if (Slot == 9)
		{
			// The guard's counter: her skill learned, a guarded strike just taken, guard held longer than a direction
			// toward the strike's side (none away from it), and she faces the way she presses.
			if (!HasSkill(CounterSkill) || CounterWindow < 1)
			{
				return false;
			}
			const int32 Guarding = Inputs.HeldTicks(Guard);
			int32 Toward = Inputs.HeldTicks(Inputs.LongerHeld(Left, Right));
			if (CounterSide < 0 && Inputs.HeldTicks(Right) != 0)
			{
				Toward = 0;
			}
			if (0 < CounterSide && Inputs.HeldTicks(Left) != 0)
			{
				Toward = 0;
			}
			Commands[9].State &= ~Command::Triggered;
			if (!Grounded())
			{
				return false;
			}
			if (1 < static_cast<uint16>(Action() - ObjectAction::Guard) || !Inputs.Held(Guard) || Guarding <= Toward
				|| Toward < 1)
			{
				return true;
			}
			if ((FacingX < 0.0f && Inputs.Held(Right)) || (0.0f < FacingX && Inputs.Held(Left)))
			{
				return false;
			}
			Commands[9].State |= Command::Triggered;
			Commands[CommandSlot::SideAttack].State &= ~Command::Triggered;
			return true;
		}
		if (Slot == 8)
		{
			// Out of the glide, square dives; in the air, its own input.
			if (Grounded())
			{
				return true;
			}
			if ((Action() == PlayerAction::Glide && Inputs.Held(Square)) || Inputs.Held(Skill))
			{
				Commands[8].State |= Command::Triggered;
			}
			return true;
		}
		return false;
	}
}
