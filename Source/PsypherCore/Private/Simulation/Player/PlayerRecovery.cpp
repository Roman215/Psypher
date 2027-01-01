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
		namespace Parameter
		{
			/** The frames she is out of play after righting herself. */
			constexpr std::size_t RecoveryInvincible = 0x173;
		}

		constexpr uint32 OutOfPlay = 1u << 16;
	}

	int32 FRefinedPlayer::StrugglePresses() const
	{
		// The pad's first thirteen buttons but the ninth, each pressed this frame.
		if (Pending.Inputs == nullptr)
		{
			return 0;
		}
		int32 Presses = 0;
		for (uint8 Index = 0; Index <= 12; ++Index)
		{
			if (Index != 8 && (*Pending.Inputs)[static_cast<ELogicalInput>(Index)].IsPressed())
			{
				++Presses;
			}
		}
		return Presses;
	}

	void FRefinedPlayer::WarnOfHitPoints()
	{
		constexpr std::size_t StartShare = 0x1A8, LeastInterval = 0x1A9;
		constexpr uint16 Unwarned = 125;
		if (Action() == Unwarned || InPlainForm())
		{
			return;
		}
		const float Start = Parameters.Float(StartShare), Share = HitPointShare();
		if (Start <= Share)
		{
			WarningFrames = 0;
			return;
		}
		const int32 Interval = std::max(static_cast<int32>(Share * 128.0f / Start),
			static_cast<int32>(Parameters.Float(LeastInterval)));
		if (WarningFrames % Interval == 0)
		{
			Flash(Interval / 2, {0xFF, 0x40, 0x00, 0xA0});
		}
		++WarningFrames;
	}

	bool FRefinedPlayer::KeepsColoursUnseen() const
	{
		return InEventAction() || InFinishingArt() || HeldBy() != nullptr;
	}

	void FRefinedPlayer::Invincibility()
	{
		const FLogicalInputs* Inputs = Pending.Inputs;
		// The guard's window: alive, neither stunned, frozen nor bound, with guard pressed these last ten frames she is
		// guarding, unless down or dying; in game mode 2 she is besides while she stands, walks, crouches or makes her
		// first two strikes.
		if (HitPoints != 0)
		{
			constexpr int32 GuardWindow = 11;
			const bool bPressed = !HasEffect(EffectKind::Stun) && !HasEffect(EffectKind::Freeze)
				&& !HasEffect(EffectKind::Bound) && Inputs != nullptr && Inputs->Held(ELogicalInput::Guard)
				&& Inputs->HeldTicks(ELogicalInput::Guard) < GuardWindow;
			const uint16 Number = Action();
			const bool bStance = CombatSettings().GameMode == 2
				&& (static_cast<uint16>(Number - ObjectAction::Idle) <= 1 || static_cast<uint16>(Number - 100) <= 1
					|| Number == PlayerAction::Crouch);
			if ((bStance || bPressed) && Number != ObjectAction::Down && Number != ObjectAction::Death)
			{
				ObjectFlags[0] |= Object::Guarding;
			}
			// Gwendolyn's guard turns shots back once she has learned to.
			constexpr int32 TurnShotsSkill = 0x76;
			if (Number == PlayerAction::Guard && Character == PlayerCharacter::Gwendolyn && HasSkill(TurnShotsSkill))
			{
				ObjectFlags[0] |= Object::TurnsShots;
			}
		}
		// The first frames R1 is held, outside a dash, she is out of play.
		constexpr int32 DashGrace = 20;
		if (Inputs != nullptr && Action() != PlayerAction::Dash && Inputs->Held(ELogicalInput::Dash)
			&& Inputs->HeldTicks(ELogicalInput::Dash) < DashGrace)
		{
			ObjectFlags[0] |= OutOfPlay;
		}
		if (0 < InvincibleFrames)
		{
			ObjectFlags[0] |= OutOfPlay;
		}
		const bool bPaused = Objects != nullptr && Objects->Paused();
		if (!bPaused && 0 < InvincibleFrames)
		{
			if ((InvincibleFrames & 2) != 0)
			{
				ObjectFlags[2] |= Object2::Hidden;
			}
			--InvincibleFrames;
		}
	}

	bool FRefinedPlayer::DownFlight(uint32 Level)
	{
		// Thrown down dead, four frames on, she jolts the camera across and the stage slows for 30 frames.
		if (HitPoints == 0 && Sequence.Ages()[0] == 4 && Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Horizontal, {0.0f, 8.0f, 16.0f, 0.8f, 20});
			Objects->Pause().SlowTicks = 30;
		}
		// Alive and not stunned, she may right herself, and is out of play a while for it.
		if (0 < HitPoints && !HasEffect(EffectKind::Stun) && AskCommands(true, 1u << CommandSlot::Recovery, 2))
		{
			InvincibleFrames = Parameters.Int(Parameter::RecoveryInvincible);
		}
		return FRefinedObject::DownFlight(Level);
	}

	void FRefinedPlayer::RecoveryAction()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			// Her speed keeps its way, held to 15.
			float& SpeedY = Body.Ground.VerticalVelocity;
			const float Speed = std::sqrt(VelocityX * VelocityX + SpeedY * SpeedY);
			const float Held = std::min(15.0f, Speed);
			float WayX = 0.0f, WayY = 0.0f;
			if (1.1920929e-07f <= Speed)
			{
				const float Inverse = 1.0f / Speed;
				WayX = Inverse * VelocityX;
				WayY = Inverse * SpeedY;
			}
			VelocityX = Held * WayX;
			SpeedY = Held * WayY;
			SetAnimation(20014);
		}
		if (AnimationEnded() || Grounded())
		{
			EndAction(0);
		}
		Gravity = 0.3f;
		AskCommands(true, 0xFFFFFFFFu, 2);
	}

	void FRefinedPlayer::DrainReturned(int32 Kind, int32 Value)
	{
		constexpr int32 HealingDrain = 7;
		if (Kind == HealingDrain)
		{
			Flash(50, FlashColour::Struck);
			Heal(Value);
		}
	}
}
