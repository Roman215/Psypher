#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Effects/CriticalFlash.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t LuckMaximum = 218, CriticalRate = 6629;
			/** The frames the critical strike holds the stage still before its finish. */
			constexpr std::size_t CriticalPause = 364;
		}

	}

	void FRefinedPlayer::RaiseChargeTrail(float Turn, int32 Animation)
	{
		if (Objects == nullptr)
		{
			return;
		}
		// The trail it left last ends.
		if (const std::shared_ptr<FStageEffect> Last = ChargeTrailEffect.lock())
		{
			Last->End();
		}
		FStageEffect& Effect = Objects->HitEffects().Make(StageEffectKind::Plain);
		if (const FSpriteAnimationSet* Common = Objects->EffectAnimations())
		{
			Effect.SetAnimation(*Common, Animation);
		}
		Effect.Direction = {FacingX, 0.0f};
		float Turned = Combat::RandomBetween(Random, Turn, Turn);
		if (FacingX < 0.0f)
		{
			Turned = -Turned;
		}
		Effect.Turn = Turned;
		const uint16 Angle = Simulation::TableAngle(Turned);
		const std::span<const float> Quarter = GameQuarterSine();
		const float Across = Simulation::TableSine(Quarter, static_cast<uint16>(Angle + 0x4000)) * FacingX * DrawScale[0];
		const float Down = Simulation::TableSine(Quarter, Angle) * FacingX * DrawScale[1];
		Effect.Scale = {DrawScale[0], DrawScale[1]};
		Effect.AttachAtCentre(*this, true, -1);
		Effect.Offset = {DrawScale[0] * (Across * 50.0f + FacingX * 50.0f), Down * 50.0f * DrawScale[1]};
		ChargeTrailEffect = Effect.weak_from_this();
	}

	void FRefinedPlayer::AirComboGravity(std::size_t KeepFalling, std::size_t KeepRising, std::size_t RideGravity,
		std::size_t FallGravity, std::size_t RiseGravity, bool& bRideTaken)
	{
		// Riding the body her strike last struck while it is aloft: its rise taken once, then her own speed kept by a
		// share, under the ride's gravity.
		if (StruckTarget != nullptr && StruckTarget->RiddenAloft())
		{
			float Rise = Body.Ground.VerticalVelocity;
			if (!bRideTaken)
			{
				Rise = std::max(0.0f, StruckTarget->Velocity()[1]);
				Body.Ground.VerticalVelocity = Rise;
				bRideTaken = true;
			}
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity,
				Parameters.Float(Rise < 0.0f ? KeepRising : KeepFalling));
			Gravity = Parameters.Float(RideGravity);
			return;
		}
		Gravity = Parameters.Float(Body.Ground.VerticalVelocity >= 0.0f ? FallGravity : RiseGravity);
	}

	void FRefinedPlayer::SetAttack(int32 Attack)
	{
		AttackId = LevelAttack(CharacterAttack(Attack));
	}

	int32 FRefinedPlayer::LevelAttack(int32 Attack) const
	{
		const int32 Skill = AttackSkill(Attack);
		if (Skill < 0)
		{
			return Attack;
		}
		const int32 Level = Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)];
		return 1 < Level ? Attack - 1 + Level : Attack;
	}

	void FRefinedPlayer::Launch(float Speed)
	{
		// Forward only while a direction is held: the held direction's magnitude, by the facing.
		const float Held = HeldDirection(0.0f);
		const float Magnitude = Held < 0.0f ? -Held : Held;
		VelocityX = Magnitude * Speed * FacingX;
		++Launches;
	}

	bool FRefinedPlayer::RollCritical()
	{
		const float LuckMaximum = Parameters.Float(Parameter::LuckMaximum);
		const float Fortune = CurrentLuck();
		if (std::fabs(Fortune) < 1.1920929e-07f)
		{
			return false;
		}
		++CriticalMisses;
		const int32 Chance = static_cast<int32>(Parameters.Float(Parameter::CriticalRate) * (Fortune / LuckMaximum)
			* 1000.0f);
		if (Chance == 0)
		{
			return false;
		}
		// Each strike without one raises the odds by a quarter of them per 10,000/odds strikes.
		const int32 Period = 10000 / Chance;
		const float Scale = Period == 0 ? 1.0f : static_cast<float>(Period);
		const float Growth = static_cast<float>(CriticalMisses) / Scale + -1.0f;
		const int32 Odds = std::min(static_cast<int32>(static_cast<float>(Chance)
			+ static_cast<float>(Chance / 4) * Growth), 100000);
		const uint32 Roll = Random.Next();
		++Draws;
		if (static_cast<int32>(Roll % 100000u) < Odds)
		{
			constexpr int32 CriticalSound = 100829;
			PlaySound(CriticalSound);
			CriticalMisses = 0;
			return true;
		}
		return false;
	}

	bool FRefinedPlayer::CriticalChain(uint32 Level, int32 Animation, int32 Attack, bool bHeld)
	{
		// Unless it struck, her steps are quiet; she is out of play throughout.
		if ((Body.Motion.ContactFlags & Contact::Struck) == 0)
		{
			ActionFlags |= Action::Quiet;
		}
		ObjectFlags[0] |= Object::Sixteen;
		constexpr uint32 PauseEvent = 1u << 7, FinishEvent = 1u << 6;
		const auto PauseStage = [this]
		{
			// The stage's objects stand still but her, while she runs through the pause.
			if (Objects != nullptr)
			{
				Objects->Pause().Objects.Request(1);
			}
			ObjectFlags[1] |= 1u << 6;
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			Gravity = 0.0f;
			if (Sequence.OnEntry(Level, true))
			{
				Launches = 100000;
				Body.Motion.ContactFlags &= ~Contact::SkipToMarker;
				ChangeAnimation(Animation);
			}
			if ((BodyEvents.Flags & PauseEvent) != 0)
			{
				BodyEvents.Flags &= ~PauseEvent;
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			Gravity = 0.0f;
			PauseStage();
			if (bHeld)
			{
				ObjectFlags[0] |= Object::TwentyFour;
			}
			if ((BodyEvents.Flags & FinishEvent) != 0)
			{
				BodyEvents.Flags &= ~FinishEvent;
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true) && Objects != nullptr)
			{
				FCriticalFlash::Raise(Objects->HitEffects(), *this, Parameters, 5);
			}
			ObjectFlags[0] |= Object::TwentyFour;
			Gravity = 0.0f;
			PauseStage();
			if (static_cast<uint32>(Parameters.Int(Parameter::CriticalPause)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(BodySprite.Animation + 1);
				Launches = 0;
			}
			SetAttack(Attack);
			if (AnimationEnded())
			{
				return true;
			}
			break;
		default:
			break;
		}
		ObjectFlags[0] |= Object::Landing;
		return false;
	}

	bool FRefinedPlayer::ContinueGroundAttack(bool bLast, bool bWithoutWindow, bool bChain)
	{
		const auto Chained = [&]
		{
			if (bChain)
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
			return true;
		};
		if (AskCommands(true, 1u << 27, 0))
		{
			return Chained();
		}
		if (AskCommands(true, 0x24000000u, 2))
		{
			return true;
		}
		if (AskCommands(true, 1u << 2, 0))
		{
			return Chained();
		}
		const uint32 Mode = bWithoutWindow ? 0 : 2;
		const uint32 Next = bLast ? 0x38u : 0x3Bu;
		if (AskCommands(true, 1u << 4, Mode))
		{
			return Chained();
		}
		if (!AskCommands(true, Next, Mode) && !AskCommands(true, (Next & 0x33u) ^ 0xCBFFFFF7u, 2))
		{
			if (bLast || !AskCommands(true, 0x40000000u, 2))
			{
				return false;
			}
		}
		return Chained();
	}

	bool FRefinedPlayer::ContinueAirAttack(bool bLast, bool bWithoutWindow, bool bChain)
	{
		if (AskCommands(true, 1u << 27, 0))
		{
			if (bChain)
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
			return true;
		}
		if (AskCommands(true, 1u << 26, 2))
		{
			return true;
		}
		const uint32 Mode = bWithoutWindow ? 0 : 2;
		bool bTaken = true;
		if (!AskCommands(true, 1u << 2, 0))
		{
			uint32 Next = 0x7Bu;
			if (bLast)
			{
				Next = 0x48u;
			}
			else if (AskCommands(true, 1u << 4, Mode))
			{
				Next = 0;
			}
			if (Next != 0 && !AskCommands(true, Next, Mode))
			{
				const bool bLeft = AskCommands(true, bLast ? 0xABFFFFFCu : 0xBFFFFFFFu, 2);
				bChain = bWithoutWindow;
				if (!bLeft)
				{
					if (bLast)
					{
						return false;
					}
					bTaken = AskCommands(true, 0x40000000u, 2);
					if (!bTaken)
					{
						return false;
					}
				}
			}
		}
		if (bChain)
		{
			Body.Motion.ContactFlags |= Contact::SkipToMarker;
			bTaken = true;
		}
		return bTaken;
	}
}
