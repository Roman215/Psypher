#include "Simulation/Player/Mercedes.h"

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/MercedesParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = MercedesParameter;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;
		/** The ability that quickens her flight, and the blessing that does. */
		constexpr int32 FlightSkill = 0x8E, FasterAura = 0x2D;
		/** Her flight's poses: taking flight; the boost's start, dash and end; the evade's two. */
		constexpr int32 TakeFlight = 0x5B, BoostStart = 0x6C, BoostDash = 0x6D, BoostEnd = 0x6E, EvadeFirst = 0x8B,
			EvadeSecond = 0x8C;
		/** The common effects' powder of her boost. */
		constexpr int32 BoostPowder = 0x274;

		/** The stick's way as her flight reads it, in degrees: one of eight, or none. */
		bool FlightAngle(float Across, float Down, float& Degrees)
		{
			if (Epsilon <= std::fabs(Across))
			{
				if (0.0f < Across)
				{
					Degrees = Epsilon <= Down ? 45.0f : (-Epsilon < Down ? 0.0f : 315.0f);
				}
				else
				{
					Degrees = Epsilon <= Down ? 135.0f : (-Epsilon < Down ? 180.0f : 225.0f);
				}
				return true;
			}
			if (std::fabs(Down) < Epsilon)
			{
				return false;
			}
			Degrees = 0.0f < Down ? 90.0f : 270.0f;
			return true;
		}
	}

	bool FMercedes::FlightPush(int32 Mode)
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		const float Down = Inputs.Held(ELogicalInput::Up) ? -1.0f : (Inputs.Held(ELogicalInput::Down) ? 1.0f : 0.0f);
		float Degrees = 0.0f;
		if (!FlightAngle(HeldDirection(0.0f), Down, Degrees))
		{
			return false;
		}
		const uint16 Angle = Simulation::TableAngle(Degrees * 0.017453292f);
		const std::span<const float> Quarter = GameQuarterSine();
		const float Cosine = Simulation::TableSine(Quarter, static_cast<uint16>(Angle + 0x4000));
		const float Sine = Simulation::TableSine(Quarter, Angle);
		if (OnShootingStage() && (Mode == 0 || Mode == 2))
		{
			// Flying a stage flown through, her move and her dash are speeds of their own, set outright.
			const float Speed = Parameters.Float(Mode == 0 ? Parameter::FlownMove : Parameter::FlownDash);
			SetVelocity({Speed * Cosine, Speed * Sine});
			return true;
		}
		if (Mode == 6)
		{
			// Her boost: its push gains on itself up to its limit, along the way.
			const float Across = std::min(Parameters.Float(Parameter::BoostAcrossLimit),
				std::fabs(Boost[0]) + Parameters.Float(Parameter::BoostAcross));
			const float Downward = std::min(Parameters.Float(Parameter::BoostDownLimit),
				std::fabs(Boost[1]) + Parameters.Float(Parameter::BoostDown));
			Boost = {Across * Cosine, Downward * Sine};
			return true;
		}
		// Quickened by the faster aura, by her ability and by the run's speed-up.
		float Share = 0.0f;
		if (HasEffect(FasterAura))
		{
			Share = Parameters.Float(Parameter::AuraQuickening) + 0.0f;
		}
		if (const FSkillRecord* Record = AbilityRecord(FlightSkill))
		{
			Share = Share + static_cast<float>(Record->Values[0]) * 0.01f;
		}
		const float Rate = Share + SpeedScale;
		float& Rise = Body.Ground.VerticalVelocity;
		std::size_t Top = Parameter::MoveTop;
		const bool bFree = (FlightFlags & Flight::Free) != 0;
		if (Mode == 0 && (FlightFlags & Flight::RapidAim) != 0)
		{
			// Rapid fire holds her to a slow drift.
			VelocityX = Parameters.Float(Parameter::HoldAcross) * Rate * Cosine + VelocityX;
			Rise = Parameters.Float(Parameter::HoldDown) * Rate * Sine + Rise;
			Top = Parameter::HoldTop;
		}
		else if (Mode == 2)
		{
			VelocityX = Parameters.Float(Parameter::DashAcross) * Cosine * Rate + VelocityX;
			Rise = Parameters.Float(Parameter::DashDown) * Sine * Rate + Rise;
			Top = Parameter::DashTop;
		}
		else if (Mode == 0 || Mode == 1)
		{
			const bool bSlow = Mode == 1;
			const std::size_t Across = bFree ? (bSlow ? Parameter::FreeSlowAcross : Parameter::FreeMoveAcross)
				: (bSlow ? Parameter::SlowAcross : Parameter::MoveAcross);
			const std::size_t Downward = bFree ? (bSlow ? Parameter::FreeSlowDown : Parameter::FreeMoveDown)
				: (bSlow ? Parameter::SlowDown : Parameter::MoveDown);
			VelocityX = Parameters.Float(Across) * (Cosine * Rate) + VelocityX;
			Rise = bFree ? Parameters.Float(Downward) * Rate * Sine + Rise : Parameters.Float(Downward) * Sine * Rate + Rise;
			Top = bFree ? (bSlow ? Parameter::FreeSlowTop : Parameter::FreeMoveTop)
				: (bSlow ? Parameter::SlowTop : Parameter::MoveTop);
		}
		else
		{
			return true;
		}
		LimitSpeed(Parameters.Float(Top) * Rate);
		return true;
	}

	bool FMercedes::WalkStep()
	{
		if (!Flying())
		{
			return FRefinedPlayer::WalkStep();
		}
		// Flying, her walk is her flight about the stage in eight ways.
		Gravity = Parameters.Float(Parameter::HoverGravity);
		switch (Sequence.Steps()[1])
		{
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(10005);
			}
			FlightPush(1);
			VelocityX = Keep(VelocityX, 0.97f);
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.97f);
			if (AnimationEnded() || ((FlightFlags & Flight::RapidAim) == 0 && TurnAsked(0)))
			{
				EndAction(0);
				return true;
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				bWalkStarting = false;
			}
			KeepFlownSpeed();
			FlightPush(0);
			switch (Sequence.Steps()[2])
			{
			case 2:
				// Its way changed: it sets off again.
				if (Sequence.OnEntry(2, true))
				{
					SetAnimation(10003);
				}
				if (AnimationEnded())
				{
					Sequence.SetStep(2, 0);
				}
				break;
			case 1:
				// Let go: a moment's grace, then it stops.
				if (Sequence.Ages()[2] < 5)
				{
					if (!CommandReleased(CommandSlot::Walk, 0))
					{
						Sequence.SetStep(2, 0);
					}
				}
				else
				{
					Sequence.SetStep(1, 2);
				}
				break;
			case 0:
				// Flying a stage flown through, she never lets go of it.
				if (!OnShootingStage() && CommandReleased(CommandSlot::Walk, 0))
				{
					Sequence.SetStep(2, 1);
					break;
				}
				if (Sequence.OnEntry(2, true))
				{
					SetAnimation(10004);
				}
				if (BodySprite.Animation != MapAnimation(10004))
				{
					Sequence.SetStep(2, 2);
				}
				break;
			default:
				break;
			}
			break;
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				// Setting off, turned the way held (unless rapid fire holds her facing); flying a stage flown through,
				// turned right.
				bWalkStarting = true;
				const float Way = HeldDirection(FacingX);
				const bool bTurning = (0.0f < Way && FacingX <= 0.0f) || (Way < 0.0f && 0.0f < FacingX);
				if (OnShootingStage())
				{
					FacingX = 1.0f;
					SetAnimation(10003);
				}
				else if ((FlightFlags & Flight::RapidAim) == 0 && bTurning)
				{
					FacingX = Way;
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
			KeepFlownSpeed();
			FlightPush(0);
			break;
		default:
			break;
		}
		// Flying a stage flown through: the battle won ends it, else only her shots and her dash are taken.
		if (OnShootingStage())
		{
			if (!AskStageEnd() && !AskCommands(true, 0x8000020u, 0))
			{
				AskCommands(true, 2u, 2);
			}
			return false;
		}
		// The commands it may give way to (the side attack first), or a turn: it stops.
		if (AskCommands(true, 0x20000u, 0) || AskCommands(true, 0x20u, 0))
		{
			return false;
		}
		const bool bTurn = (FlightFlags & Flight::RapidAim) == 0 && TurnAsked(0);
		if (!bTurn)
		{
			if (AskCommands(true, 0x0C000000u, 0) || AskCommands(true, 0x1800000Fu, 2)
				|| !AskCommands(false, 0xBFFFFFFFu, 2))
			{
				return false;
			}
		}
		Sequence.SetStep(1, 2);
		return false;
	}

	void FMercedes::KeepFlownSpeed()
	{
		if (OnShootingStage())
		{
			VelocityX = Keep(VelocityX, 0.8f);
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.8f);
		}
	}

	void FMercedes::FlyAction()
	{
		// Taking flight: her speed kept, no gravity, rising no further down, then any command.
		ObjectFlags[0] |= Object::OwnMotion;
		Commands[17].State |= Command::Held;
		VelocityX = Keep(VelocityX, 0.95f);
		Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.95f);
		Gravity = 0.0f;
		FlightPush(0);
		if (Sequence.OnEntry(1, true))
		{
			FlightFlags |= Flight::Flying;
			Commands[CommandSlot::Glide].State |= Command::Held;
			if (0.0f < Body.Ground.VerticalVelocity)
			{
				Body.Ground.VerticalVelocity = 0.0f;
			}
			ChangeAnimation(TakeFlight);
		}
		AskCommands(true, 0x08000000u, 0);
		if ((Body.Motion.ContactFlags & Contact::CancelWindow) != 0)
		{
			AskCommands(true, 0xFFFFFFFFu, 0);
		}
		if (AnimationEnded())
		{
			EndAction(3);
		}
	}

	void FMercedes::SideAttack()
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		ObjectFlags[0] |= Object::OwnMotion;
		if (Inputs.Pressed(ELogicalInput::Dash) || Inputs.Pressed(ELogicalInput::Square))
		{
			// Each press boosts her, and her powder trails from her again.
			FlightPush(6);
			EndDashPowder(10);
			if ((Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) == 0)
			{
				RaiseDashPowder();
			}
		}
		if ((FlightFlags & Flight::Free) != 0)
		{
			VelocityX = Keep(VelocityX, Parameters.Float(Parameter::HoverSlowingAcross));
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity,
				Parameters.Float(Parameter::HoverSlowingDown));
		}
		Gravity = Parameters.Float(Parameter::HoverGravity);
		// A turn asked (rapid fire holds her facing).
		const auto Turning = [this] { return (FlightFlags & Flight::RapidAim) == 0 && TurnAsked(0); };
		switch (Sequence.Steps()[1])
		{
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(BoostEnd);
			}
			FlightPush(1);
			if (AnimationEnded() || Turning())
			{
				EndAction(0);
				return;
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				FlightFlags |= Flight::Flying;
				ChangeAnimation(BoostDash);
			}
			FlightPush(2);
			if (!AskCommands(false, 0x20u, 4) || Turning())
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(BoostStart);
			}
			FlightPush(0);
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		default:
			break;
		}
		AskCommands(true, 0x08000040u, 0);
	}

	void FMercedes::RaiseDashPowder()
	{
		if (Objects == nullptr || Objects->EffectAnimations() == nullptr)
		{
			return;
		}
		FStageEffect& Powder = Objects->HitEffects().Make(StageEffectKind::Plain);
		Powder.SetAnimation(*Objects->EffectAnimations(), BoostPowder);
		Powder.Place = DamageCentre();
		Powder.Direction = {FacingX, 0.0f};
		Powder.Layer = 2;
		const float Speed = Parameters.Float(Parameter::PowderSpeed);
		Powder.Speed = {Speed * VelocityX, Speed * Body.Ground.VerticalVelocity};
		Powder.AttachAtCentre(*this, false, -1);
		DashPowder = Powder.weak_from_this();
	}

	void FMercedes::EndDashPowder(int32 Frames)
	{
		if (const std::shared_ptr<FStageEffect> Powder = DashPowder.lock())
		{
			Powder->FadeOut(Frames);
		}
		DashPowder.reset();
	}

	bool FMercedes::FlightEvade(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			ActionFlags |= Action::Quiet;
			ObjectFlags[0] |= Object::Evading;
			if (Sequence.OnEntry(Level, true))
			{
				// Back the way held away from, or back from her facing (which a stage flown through keeps).
				if (!OnShootingStage())
				{
					FacingX = -HeldDirection(-FacingX);
				}
				SetAnimation(EvadeFirst);
				VelocityX = -(Parameters.Float(Parameter::EvadeSpeed) * FacingX);
				return false;
			}
			Gravity = 0.0f;
			VelocityX = Keep(VelocityX, Parameters.Float(Parameter::EvadeSlowingAcross));
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity,
				Parameters.Float(Parameter::EvadeSlowingDown));
			if (static_cast<uint32>(Parameters.Int(Parameter::EvadeFrames)) <= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(EvadeSecond);
			}
			Gravity = 0.0f;
			VelocityX = Keep(VelocityX, Parameters.Float(Parameter::EvadeEndSlowingAcross));
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity,
				Parameters.Float(Parameter::EvadeEndSlowingDown));
			return AnimationEnded();
		default:
			return false;
		}
	}
}
