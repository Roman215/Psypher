#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"

#include <algorithm>

namespace Psypher
{
	using namespace PlayerFlags;
	using PlayerMotion::TowardZero;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t EvadeGrace = 257, EvadeGroundSpeed = 258, EvadeFriction = 259, EvadeAirSpeedX = 260,
				EvadeAirSpeedY = 261, EvadeCancelTime = 262, GuardRiseGravity = 271, GuardFallGravity = 272,
				ShortPressWait = 421;
			/** A guard riding a struck body: its gravity, and the share of its speed it keeps rising and falling (the air
			 * combo's, Gwendolyn's parameters for every character). */
			constexpr std::size_t RideGravity = 627, RideRiseSlowing = 628, RideFallSlowing = 629;
		}

		namespace Mask
		{
			constexpr uint32 GuardTakes = 0x0F00007F, GuardLeaves = 0x8FFFFFFF, HoldLeaves = 0x8FFFFDFF,
				EvadeChain = 0x9FFFFFFF, EvadeLanding = 0xDFFFFFFF, EvadeEarly = 0x0C000000,
				EvadeAirEarly = 0x0C000080;
		}
	}

	void FRefinedPlayer::GuardAction()
	{
		Drag = 0.1f;
		ObjectFlags[0] |= Object::Guarding;
		if ((ObjectFlags[0] & Object::Floating) != 0)
		{
			VelocityX = TowardZero(VelocityX, 1.0f);
			Body.Ground.VerticalVelocity = TowardZero(Body.Ground.VerticalVelocity, 0.9f);
			Gravity = 0.07f;
		}
		if (Guard(1))
		{
			EndAction(0);
		}
	}

	bool FRefinedPlayer::Guard(uint32 Level)
	{
		ObjectFlags[0] |= Object::OwnMotion;
		if (InFlight())
		{
			// Flying, her guard floats where it is, slowing.
			Gravity = 0.0f;
			VelocityX = TowardZero(VelocityX, 0.1f);
			Body.Ground.VerticalVelocity = TowardZero(Body.Ground.VerticalVelocity, 0.1f);
		}
		else if (Sequence.Ages()[Level] < 10 || !Grounded())
		{
			// Guarding just after striking a body off the ground, she rides it as the air combo does.
			const bool bRide = StruckTarget != nullptr && 0 < LastStrikeFrames && !StruckTarget->Grounded();
			const bool bFalling = Body.Ground.VerticalVelocity >= 0.0f;
			if (bRide)
			{
				Body.Ground.VerticalVelocity = PlayerMotion::Keep(Body.Ground.VerticalVelocity,
					Parameters.Float(bFalling ? Parameter::RideFallSlowing : Parameter::RideRiseSlowing));
				Gravity = Parameters.Float(Parameter::RideGravity);
			}
			else
			{
				Gravity = Parameters.Float(bFalling ? Parameter::GuardFallGravity : Parameter::GuardRiseGravity);
			}
		}
		else
		{
			if (Body.Ground.VerticalVelocity >= 0.0f)
			{
				Gravity = 0.4f;
			}
			VelocityX = TowardZero(VelocityX, 0.1f);
		}
		const bool bJustLanded = Grounded() && !Body.Ground.PreviouslyGrounded;
		const auto EndLanded = [this]
		{
			Sequence.StopRepeating = true;
			EndAction(4);
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				const int16 Playing = BodySprite.Animation;
				if (Playing == MapAnimation(10032) || Playing == MapAnimation(10033))
				{
					Sequence.SetStep(Level, 2);
					return false;
				}
				SetAnimation(10031);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			if (bJustLanded)
			{
				EndLanded();
				return false;
			}
			if (AskCommands(true, Mask::GuardTakes, 0))
			{
				return false;
			}
			if (MapAnimation(10041) >= 0 && Grounded() && TurnAsked(0))
			{
				Sequence.SetStep(1, 1);
				return false;
			}
			if (AskCommands(false, Mask::GuardLeaves, 0) || CommandReleased(CommandSlot::Guard, 0))
			{
				Sequence.SetStep(1, 3);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				FacingX = -FacingX;
				Body.Ground.VerticalVelocity = 0.0f;
				SetAnimation(10041);
				Commands[CommandSlot::SideAttack].State |= Command::Held;
			}
			if (!AnimationEnded())
			{
				AskCommands(true, Mask::GuardTakes, 0);
				return false;
			}
			Sequence.SetStep(Level, 2);
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10032);
				if (FAttachedEffect* Potion = FindEffect(EffectKind::Unseen))
				{
					Potion->End();
				}
			}
			if (AskCommands(true, Mask::GuardTakes, 0))
			{
				return false;
			}
			if (Grounded() && TurnAsked(0))
			{
				Sequence.SetStep(1, 1);
				return false;
			}
			if (AskCommands(true, 1u << 9, 2))
			{
				return false;
			}
			if (AskCommands(false, Mask::HoldLeaves, 2) || CommandReleased(CommandSlot::Guard, 0))
			{
				Sequence.SetStep(1, 3);
				return false;
			}
			if (Sequence.Steps()[2] == 1)
			{
				if (Grounded())
				{
					Sequence.SetStep(1, 0);
				}
				return false;
			}
			if (Sequence.Steps()[2] == 0 && Sequence.OnEntry(2, true) && !Grounded())
			{
				Sequence.SetStep(2, 1);
			}
			return false;
		case 3:
		{
			ObjectFlags[0] |= Object::Landing;
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10034);
			}
			if (AnimationEnded())
			{
				return true;
			}
			const bool bGrounded = Grounded();
			if (!AskCommands(true, 3u, 0) && AskCommands(true, bGrounded ? 0xFFFFFFFFu : 0xBFFFFFFFu, 2))
			{
				Sequence.StopRepeating = true;
			}
			if (bJustLanded)
			{
				EndLanded();
			}
			return false;
		}
		default:
			return false;
		}
	}

	void FRefinedPlayer::DashAction()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		if (Sequence.Ages()[0] <= static_cast<uint32>(Parameters.Int(Parameter::EvadeGrace)))
		{
			ObjectFlags[0] |= Object::DashGrace;
		}
		ObjectFlags[0] |= Object::Walking;
		if (DashEvade(1))
		{
			EndAction(0);
		}
	}

	bool FRefinedPlayer::Evade(uint32 Level)
	{
		const float CancelTime = static_cast<float>(Parameters.Int(Parameter::EvadeCancelTime));
		const uint32 Next = Level + 1;
		const auto ChainInAir = [this]
		{
			if (AskCommands(true, Mask::EvadeChain, 2))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			Commands[CommandSlot::Dash].State |= Command::Held;
			ActionFlags |= Action::Quiet;
			// Away from the held direction, or on along the facing.
			float Away = DirectionOverride;
			if (Away == 0.0f)
			{
				Away = Current->Inputs->Held(ELogicalInput::Left) ? -1.0f : -FacingX;
				if (Current->Inputs->Held(ELogicalInput::Right))
				{
					Away = 1.0f;
				}
			}
			FacingX = -Away;
			Sequence.SetStep(Level, Grounded() ? 1 : 2);
			EvadeBegun();
			return false;
		}
		case 1:
			ActionFlags |= Action::Quiet;
			ObjectFlags[0] |= Object::Evading;
			Drag = 0.0f;
			switch (Sequence.Steps()[Next])
			{
			case 0:
				VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::EvadeFriction));
				if (Sequence.OnEntry(Next, true))
				{
					SetAnimation(20007);
					VelocityX = -(Parameters.Float(Parameter::EvadeGroundSpeed) * FacingX);
					return false;
				}
				if (!AnimationEnded())
				{
					if (CancelTime <= BodySprite.Time)
					{
						AskCommands(true, Mask::EvadeEarly, 0);
					}
					return false;
				}
				Sequence.SetStep(Next, Grounded() ? 1 : 2);
				return false;
			case 1:
				VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::EvadeFriction));
				if (Sequence.OnEntry(Next, true))
				{
					const int32 Crouching = MapAnimation(20009);
					SetAnimation(Crouching != -1 && CommandReady(CommandSlot::Crouch, 0) ? 20009 : 20008);
					return false;
				}
				if (AnimationEnded())
				{
					EndAction(0);
					return false;
				}
				if (AskCommands(true, Mask::EvadeLanding, 2))
				{
					Body.Motion.ContactFlags |= Contact::SkipToMarker;
				}
				return false;
			case 2:
				if (Sequence.OnEntry(Next, true))
				{
					SetAnimation(20008);
					return false;
				}
				if (AnimationEnded() || Grounded())
				{
					EndAction(4);
					return false;
				}
				ChainInAir();
				return false;
			default:
				return false;
			}
		case 2:
			ActionFlags |= Action::Quiet;
			ObjectFlags[0] |= Object::Evading;
			Drag = 0.0f;
			switch (Sequence.Steps()[Next])
			{
			case 0:
				if (Sequence.OnEntry(Next, true))
				{
					VelocityX = -(Parameters.Float(Parameter::EvadeAirSpeedX) * FacingX);
					Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::EvadeAirSpeedY);
					SetAnimation(20011);
					return false;
				}
				if (!AnimationEnded())
				{
					if (CancelTime <= BodySprite.Time)
					{
						AskCommands(true, Mask::EvadeAirEarly, 0);
					}
					return false;
				}
				Sequence.SetStep(Next, Grounded() ? 2 : 1);
				return false;
			case 1:
				if (Sequence.OnEntry(Next, true))
				{
					SetAnimation(20012);
					return false;
				}
				if (AnimationEnded() || Grounded())
				{
					EndAction(4);
					return false;
				}
				ChainInAir();
				return false;
			case 2:
			{
				if (Sequence.OnEntry(Next, true))
				{
					const int32 Crouching = MapAnimation(20013);
					SetAnimation(Crouching != -1 && CommandReady(CommandSlot::Crouch, 0) ? 20013 : 20012);
				}
				VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::EvadeFriction));
				if (AnimationEnded())
				{
					EndAction(0);
					return false;
				}
				ChainInAir();
				return false;
			}
			default:
				return false;
			}
		default:
			return false;
		}
	}

	bool FRefinedPlayer::DashEvade(uint32 Level)
	{
		// Mercedes and Velvet take the other evade, but not as frogs.
		if (!bFrogForm && (Character == PlayerCharacter::Mercedes || Character == PlayerCharacter::Velvet))
		{
			return EvadeTurning(Level);
		}
		return Evade(Level);
	}

	bool FRefinedPlayer::EvadeTurning(uint32 Level)
	{
		const float CancelTime = static_cast<float>(Parameters.Int(Parameter::EvadeCancelTime));
		const uint32 Next = Level + 1;
		// A command taken out of its pose skips the next pose's wind-up.
		const auto EndOrChain = [this]
		{
			if (AnimationEnded())
			{
				EndAction(0);
				return;
			}
			if (AskCommands(true, Mask::EvadeLanding, 2))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
		};
		const auto QuietOutsideWindow = [this]
		{
			if (!CommandWindowOpen())
			{
				ActionFlags |= Action::Quiet;
			}
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			Commands[CommandSlot::Dash].State |= Command::Held;
			ActionFlags |= Action::Quiet;
			// Away from the held direction, or back from the facing.
			float Away = DirectionOverride;
			if (Away == 0.0f)
			{
				Away = Current->Inputs->Held(ELogicalInput::Left) ? -1.0f : -FacingX;
				if (Current->Inputs->Held(ELogicalInput::Right))
				{
					Away = 1.0f;
				}
			}
			FacingX = -Away;
			Sequence.SetStep(Level, Grounded() ? 1 : 2);
			EvadeBegun();
			return false;
		}
		case 1:
			QuietOutsideWindow();
			ObjectFlags[0] |= Object::Evading;
			Drag = 0.0f;
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::EvadeFriction));
			if (Sequence.Steps()[Next] == 1)
			{
				if (Sequence.OnEntry(Next, true))
				{
					SetAnimation(CommandReady(CommandSlot::Crouch, 0) ? 20009 : 20008);
					return false;
				}
				QuietOutsideWindow();
				EndOrChain();
				return false;
			}
			if (Sequence.Steps()[Next] != 0)
			{
				return false;
			}
			ActionFlags |= Action::Quiet;
			if (Sequence.OnEntry(Next, true))
			{
				SetAnimation(20007);
				VelocityX = -(Parameters.Float(Parameter::EvadeGroundSpeed) * FacingX);
				return false;
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Next, 1);
				return false;
			}
			if (CancelTime <= BodySprite.Time)
			{
				AskCommands(true, Mask::EvadeEarly, 0);
			}
			return false;
		case 2:
			ObjectFlags[0] |= Object::Evading;
			Drag = 0.0f;
			if (Sequence.Steps()[Next] == 1)
			{
				if (Sequence.OnEntry(Next, true))
				{
					const bool bCrouching = MapAnimation(20013) != -1 && CommandReady(CommandSlot::Crouch, 0);
					SetAnimation(bCrouching ? 20013 : 20012);
				}
				else
				{
					QuietOutsideWindow();
					// Velvet keeps her speed only on the frames her pose marks (its event 5).
					constexpr uint32 MarkEvent = 1u << 5;
					if (Character != PlayerCharacter::Velvet || (BodyEvents.Flags & MarkEvent) != 0)
					{
						VelocityX = PlayerMotion::Keep(VelocityX, 0.77f);
					}
				}
				EndOrChain();
				return false;
			}
			if (Sequence.Steps()[Next] != 0)
			{
				return false;
			}
			ActionFlags |= Action::Quiet;
			if (Sequence.OnEntry(Next, true))
			{
				VelocityX = -(Parameters.Float(Parameter::EvadeAirSpeedX) * FacingX);
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::EvadeAirSpeedY);
				SetAnimation(20011);
				return false;
			}
			if (Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(Next, 1);
				return false;
			}
			if (CancelTime <= BodySprite.Time)
			{
				AskCommands(true, Mask::EvadeAirEarly, 0);
			}
			return false;
		default:
			return false;
		}
	}

	void FRefinedPlayer::AbsorbAction()
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		using enum ELogicalInput;
		bool bAbsorbing = Inputs.Held(Absorb);
		bool bOther = Inputs.Held(AbsorbOther);
		if (bAbsorbing && bOther)
		{
			if (Inputs.HeldTicks(Absorb) <= Inputs.HeldTicks(AbsorbOther))
			{
				bOther = false;
			}
			else
			{
				bAbsorbing = false;
			}
		}
		// R1 let go quickly is a dash, not an absorb.
		const bool bDash = !bAbsorbing && Inputs.Held(DashTap) && !bOther;
		if (Sequence.Ages()[0] <= static_cast<uint32>(Parameters.Int(Parameter::ShortPressWait)) && bDash)
		{
			Request(PlayerAction::Dash);
			return;
		}
		const bool bWindow = (Body.Motion.ContactFlags & Contact::CancelWindow) != 0;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(10067);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			if (bDash)
			{
				Request(PlayerAction::Dash);
				break;
			}
			if (bAbsorbing && bWindow)
			{
				Sequence.SetStep(1, 3);
			}
			break;
		case 1:
			// Here she draws none in; she gives out her own stock as phozons instead, every few frames while it lasts.
			if (Sequence.OnEntry(1, true))
			{
				if (Objects != nullptr)
				{
					Objects->Phozons().RemoveAbsorber(*this);
				}
				ChangeAnimation(10068);
			}
			{
				constexpr std::size_t EmitInterval = 376;
				constexpr int32 EmittedWait = 60;
				EmitPhozon(static_cast<int32>(Sequence.Ages()[1]), Parameters.Int(EmitInterval), EmittedWait);
			}
			if (bAbsorbing && !bRewardToHoldUp)
			{
				Sequence.SetStep(1, 3);
			}
			else if (!bOther || bRewardToHoldUp)
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(10069);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			AskCommands(true, 0x64000000u, 2);
			break;
		case 3:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(10064);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 4);
			}
			break;
		case 4:
			// Held, she draws phozons in from far off.
			if (Sequence.OnEntry(1, true))
			{
				if (Objects != nullptr)
				{
					Objects->Phozons().AddAbsorber(*this);
				}
				ChangeAnimation(10065);
			}
			ActionFlags |= Action::AbsorbHeld;
			AbsorbReach = 2600;
			if (bOther || !bAbsorbing || bRewardToHoldUp)
			{
				Sequence.SetStep(1, 5);
			}
			break;
		case 5:
			if (Sequence.OnEntry(1, true))
			{
				if (Objects != nullptr)
				{
					Objects->Phozons().RemoveAbsorber(*this);
				}
				SetAnimation(10066);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			if (!bOther && bWindow)
			{
				Sequence.SetStep(1, 2);
			}
			break;
		default:
			break;
		}
		if (!AskCommands(true, 1u << 21, 0))
		{
			AskCommands(true, 1u << 24, 0);
		}
	}
}
