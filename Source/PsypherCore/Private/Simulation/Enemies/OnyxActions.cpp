#include "Simulation/Enemies/Onyx.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/OnyxParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/OnyxShots.h"
#include "Text/GameTables.h"

#include <cmath>
#include <vector>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = OnyxParameter;

	namespace
	{
		/** His attacks: his uppercut, swing back and smash; his straight punches (by turns two), on the move, his rush's
		 * start; his jump press falling and landing; his tackle's turn, run, leap and halt. */
		constexpr int32 UpperAttack = 0x41E, SwingAttack = 0x41F, SmashAttack = 0x420, PunchAttack = 0x421,
			MovingPunchAttack = 0x423, RushAttack = 0x424, PressFalling = 0x425, PressLanding = 0x426,
			TackleTurnAttack = 0x427, TackleRunAttack = 0x428, TackleLeapAttack = 0x429, TackleHaltAttack = 0x42A;
		/** His second flags: not to be held. */
		constexpr uint32 Unholdable = 1u << 0;
		/** His fist's flash as it throws his uppercut's bullets; the marks his tackle leaves behind him, and how far. */
		constexpr int32 UpperFlash = 7, TackleMark = 0x9D;
		constexpr float TackleMarkBehind = 120.0f;
		/** His punches' poses by the pose before them: the punch, and the recovery. */
		constexpr int32 PunchAfter[3] = {0x72, 0x73, 0x72}, RecoveryAfter[3] = {0x74, 0x75, 0x74};
		/** His swing back's row of waves: its spacing, the step it keeps to, its count and its delay a wave. */
		constexpr float SwingWaveSpacing = 50.0f, SwingWaveStep = 320.0f;
		constexpr int32 SwingWaveCount = 10, SwingWaveDelay = 6;
		/** The longest his rocket punch waits to launch his fists. */
		constexpr uint32 RocketMostFrames = 479;
		constexpr float RadiansPerDegree = 0.017453292f;
	}

	void FOnyx::ClassAction(uint16 Action)
	{
		using namespace OnyxAction;
		bool bDone = false;
		switch (Action)
		{
		case Uppercut:
			bDone = UppercutStep();
			break;
		case SwingBack:
			bDone = SwingBackStep();
			break;
		case Smash:
			AttackId = SmashAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::SmashSpeed), 0.5f, 1, 0x5C, 0x5F, 0x60,
				Parameters.Int(Parameter::SmashWind), -1, false);
			break;
		case Straights:
			bDone = StraightsStep(1, 2);
			break;
		case MovingStraights:
			MovingStraightsAction();
			return;
		case Rush:
			bDone = RushStep(1, Parameters.Int(Parameter::RushFrames));
			break;
		case JumpPress:
		{
			const FRefinedObject& At = Engaged != nullptr ? *Engaged : *this;
			bDone = DropAttack(Parameters.Float(Parameter::PressSpeed), 2, 0xD, 0xE, 0xF, 0x10, At.Body.Motion.Position,
				PressFalling, PressLanding, static_cast<uint32>(Parameters.Int(Parameter::PressWait)), -1);
			break;
		}
		case Tackle:
			bDone = TackleStep(1, static_cast<uint32>(Parameters.Int(Parameter::TackleMostAction)) < Sequence.Ages()[0]);
			break;
		case SmallSplash:
			SplashAction(0x5C, 0x61, 0x62, Parameter::SmallSplashWind, OnyxShot::SmallSplash);
			return;
		case LargeSplash:
			SplashAction(0x25, 0x27, 0x2B, Parameter::LargeSplashWind, OnyxShot::LargeSplash);
			return;
		case Prominence:
			bDone = ProminenceStep(1, Parameters.Int(Parameter::ProminenceSeeds));
			break;
		case RocketPunch:
			bDone = RocketPunchStep(1);
			break;
		case FistsBack:
			FistsBackAction();
			return;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	void FOnyx::RaiseEffectAt(int32 Animation, std::array<float, 2> Place)
	{
		if (Objects == nullptr)
		{
			return;
		}
		FStageEffect& Effect = Objects->Effects().Make(StageEffectKind::Plain);
		Effect.SetAnimation(Animations, Animation);
		Effect.Layer = 4;
		Effect.Place = Place;
	}

	void FOnyx::LooseBullet(std::array<float, 2> From, std::array<float, 2> Way)
	{
		if (FRefinedShot* Bullet = LaunchShot(OnyxShot::Bullet, From, Way, 0))
		{
			const auto [Start, Top] = Bullet->Speeds();
			Bullet->SetStartSpeed(Combat::RandomBetween(Random, Start, Top));
		}
	}

	bool FOnyx::UppercutStep()
	{
		constexpr uint32 Level = 1;
		AttackId = UpperAttack;
		if (AttackSequence(1.0f, Parameters.Float(Parameter::UpperSpeed), 0.5f, Level, 4, 5, 6,
			Parameters.Int(Parameter::UpperWind), Parameters.Int(Parameter::UpperCooldown), false))
		{
			return true;
		}
		if (!ShotPointPosed())
		{
			return false;
		}
		const std::optional<std::array<float, 2>> Fist = BoxCorner(3, 0);
		if (!Fist)
		{
			return false;
		}
		// A flash at his fist, and bullets thrown up from it, ahead (some behind) at speeds drawn.
		RaiseEffectAt(UpperFlash, *Fist);
		for (int32 Index = 0; Index < Parameters.Int(Parameter::UpperBullets); ++Index)
		{
			const float Across = FacingX * 0.5f;
			LooseBullet(*Fist, {Combat::RandomBelow(Random, 100) < 30 ? -Across : Across, -1.0f});
		}
		return false;
	}

	bool FOnyx::SwingBackStep()
	{
		constexpr uint32 Level = 1;
		AttackId = SwingAttack;
		if (AttackSequence(1.0f, -Parameters.Float(Parameter::SwingSpeed), 0.5f, Level, 9, 0xA, 0xB,
			Parameters.Int(Parameter::SwingWind), -1, false))
		{
			return true;
		}
		if (!ShotPointPosed())
		{
			return false;
		}
		if (const std::optional<std::array<float, 2>> Fist = BoxCorner(3, 0))
		{
			// Bullets thrown behind him, each higher than the last, at their top speed.
			for (int32 Index = 0; Index < Parameters.Int(Parameter::SwingBullets); ++Index)
			{
				if (FRefinedShot* Bullet = LaunchShot(OnyxShot::Bullet, *Fist,
					{-FacingX, static_cast<float>(Index) * -0.2f}, 0))
				{
					Bullet->SetStartSpeed(Bullet->Speeds()[1]);
				}
			}
		}
		// A row of waves along the ground ahead of him, each further and later, at full power.
		std::vector<FRefinedShot*> Made;
		LaunchGroundRow(OnyxShot::SwingWave, Body.Motion.Position, FacingX * SwingWaveSpacing, SwingWaveStep, 1.0f, 0.0f,
			SwingWaveCount, 0, SwingWaveDelay, 1, &Made);
		for (FRefinedShot* Wave : Made)
		{
			Wave->GivenPower = 1.0f;
		}
		return false;
	}

	bool FOnyx::StraightsStep(uint32 Level, int32 Count)
	{
		// The pose that follows one of his punches (or his guard), by the pose before it.
		const auto After = [this](const int32 (&ByPose)[3], int32 Otherwise)
		{
			const int32 Was = BodySprite.Animation;
			return 0x71 <= Was && Was <= 0x73 ? ByPose[Was - 0x71] : Otherwise;
		};
		const uint16 Step = Sequence.Steps()[Level];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x70);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (static_cast<uint32>(Parameters.Int(Parameter::StraightWind)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 2:
			if (static_cast<uint32>(Parameters.Int(Parameter::StraightCooldown)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(After(RecoveryAfter, 0x74));
			}
			return AnimationEnded();
		default:
			break;
		}
		// His punches by turns, until he has thrown his count; then his cooldown and his recovery.
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(After(PunchAfter, 0x71));
		}
		AttackId = PunchAttack + (Step & 1);
		if (AnimationEnded())
		{
			if (Count <= Step - 3)
			{
				Sequence.SetStep(Level, 2);
			}
			else
			{
				Sequence.NextStep(Level);
			}
		}
		return false;
	}

	void FOnyx::MovingStraightsAction()
	{
		AttackId = MovingPunchAttack;
		SetVelocity({PoseMotion()[0], 0.0f});
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x70, 0x77, 0x78, Parameters.Int(Parameter::MoveStraightWind),
			Parameters.Int(Parameter::MoveStraightFrames), false))
		{
			EndAction(0);
		}
	}

	bool FOnyx::RushStep(uint32 Level, int32 Frames)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			AttackId = RushAttack;
			if (!AttackSequence(Parameters.Float(Parameter::RushStartRate), 0.0f, 0.5f, Level + 1, 0x70, 0x7A, -1,
				Parameters.Int(Parameter::RushWind), Frames, false))
			{
				return false;
			}
			// His target within his reach, he ends in a punch; else he pulls up.
			if (TargetInZone(Engaged, 0))
			{
				Sequence.NextStep(Level);
			}
			else
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 1:
			PaceAnimation(Parameters.Float(Parameter::RushFinishRate));
			return StraightsStep(Level + 1, 1);
		case 2:
			return PlayToEnd(Level + 1, 0x75);
		default:
			return false;
		}
	}

	bool FOnyx::TackleStep(uint32 Level, bool bOverlong)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				// Halted from one, he turns about into the next.
				int32 Pose = 0x13;
				if (BodySprite.Animation == 0x15)
				{
					FacingX = -FacingX;
					Pose = 0x17;
				}
				SetAnimation(Pose);
			}
			AttackId = TackleTurnAttack;
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			const float Step = Parameters.Float(Parameter::TackleGain);
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x14);
				VelocityX = Step * FacingX;
			}
			Drag = 0.0f;
			ObjectFlags[0] |= Object::NoPush;
			VelocityX = Gain(VelocityX, Step, Parameters.Float(Parameter::TackleTop));
			AttackId = TackleRunAttack;
			const int32 Age = static_cast<int32>(Sequence.Ages()[Level]);
			const int32 Least = Parameters.Int(Parameter::TackleLeast);
			if (Least < Age && TargetInZone(Engaged, 1))
			{
				Sequence.SetStep(Level, 2);
				return false;
			}
			if (Sequence.Ages()[Level] % 10 == 0)
			{
				RaiseEffectAt(TackleMark, {FacingX * -TackleMarkBehind + Body.Motion.Position[0],
					Body.Motion.Position[1]});
			}
			// Past his most frames he halts; between his least and most, once he has no target or has passed it.
			const int32 Most = Parameters.Int(Parameter::TackleMost);
			if (Most < Age || (Least < Age && (Engaged == nullptr || NotFacing(Engaged))))
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x18);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x19);
				VelocityX = Parameters.Float(Parameter::TackleLeapAcross) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::TackleLeapUp);
			}
			ObjectFlags[0] |= Object::NoPush | Object::OwnMotion;
			AttackId = TackleLeapAttack;
			Drag = 0.0f;
			if (6 <= Sequence.Ages()[Level] && Grounded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x15);
			}
			Drag = 0.0f;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::TackleSlowing));
			ObjectFlags[0] |= Object::NoPush;
			AttackId = TackleHaltAttack;
			if (3.0f <= std::fabs(VelocityX))
			{
				return false;
			}
			// Halted in time with his target behind him, he turns about and charges again; else he stands.
			Sequence.SetStep(Level, !bOverlong && Engaged != nullptr && NotFacing(Engaged) ? 0 : 5);
			return false;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x16);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FOnyx::SplashAction(int32 WindUp, int32 Active, int32 Recovery, std::size_t Wind, int32 Shot)
	{
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, WindUp, Active, Recovery, Parameters.Int(Wind), -1, false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
		{
			LaunchShot(Shot, *Hand, {FacingX, 0.0f}, 0);
		}
	}

	bool FOnyx::ProminenceStep(uint32 Level, int32 Seeds)
	{
		ObjectFlags[1] |= Object1::Weightless;
		const uint16 Step = Sequence.Steps()[Level];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x25);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x2C);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x2E);
			}
			return AnimationEnded();
		default:
			break;
		}
		// Each round of his arms raised throws up a seed from his hand, by turns either side of straight up and wider
		// every second throw, with bullets about it.
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(0x2D);
		}
		PaceAnimation(Parameters.Float(Parameter::ProminenceRate));
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
			{
				const int32 Throw = Step - 3;
				const int32 Drawn = Combat::RandomInt(Random, 0, 5);
				const int32 Wider = Throw / 2 * 25;
				const int32 Degrees = Throw % 2 == 1 ? -5 - (Drawn + Wider) : Drawn + 5 + Wider;
				std::array<float, 2> Way{0.0f, -1.0f};
				Simulation::TurnPoint(GameQuarterSine(), static_cast<float>(Degrees) * RadiansPerDegree, Way[0], Way[1]);
				LaunchShot(OnyxShot::Seed, *Hand, Way, 0);
				for (int32 Index = 0; Index < Parameters.Int(Parameter::ProminenceBullets); ++Index)
				{
					std::array<float, 2> Off = Way;
					const int32 Turn = Combat::RandomInt(Random, -10, 11);
					Simulation::TurnPoint(GameQuarterSine(), static_cast<float>(Turn) * RadiansPerDegree, Off[0], Off[1]);
					LooseBullet(*Hand, Off);
				}
			}
		}
		if (BodySprite.MainTrackTurnedBack())
		{
			if (Seeds <= Step - 2)
			{
				Sequence.SetStep(Level, 2);
			}
			else
			{
				Sequence.NextStep(Level);
			}
		}
		return false;
	}

	bool FOnyx::RocketPunchStep(uint32 Level)
	{
		ObjectFlags[0] |= Object::Twenty;
		ObjectFlags[1] |= Object1::Weightless | Object1::RefusesStagger | Object1::RefusesDown | Unholdable;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x2F);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (static_cast<uint32>(Parameters.Int(Parameter::RocketWind)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x30);
			}
			if (const std::optional<std::array<float, 2>> Fist = BoxCorner(3, 0))
			{
				// Both fists launched from his hand at his target, the second a little after the first.
				bFistsOut = true;
				constexpr int32 Kinds[2] = {OnyxShot::FirstFist, OnyxShot::SecondFist};
				constexpr int32 Delays[2] = {0, 10};
				for (int32 Index = 0; Index < 2; ++Index)
				{
					Fists[Index] = LaunchShot(Kinds[Index], *Fist, {FacingX, 0.0f}, Delays[Index]);
					if (Fists[Index] != nullptr)
					{
						static_cast<FOnyxFist*>(Fists[Index])->Aim(Engaged);
					}
				}
				Sequence.NextStep(Level);
			}
			return RocketMostFrames < Sequence.Ages()[Level];
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x30);
				VelocityX = -(Parameters.Float(Parameter::RocketKickback) * FacingX);
			}
			return BodySprite.MainTrackTurnedBack();
		default:
			return false;
		}
	}

	void FOnyx::FistsBackAction()
	{
		ObjectFlags[0] |= Object::Twenty;
		ObjectFlags[1] |= Object1::Weightless | Object1::Anchored | Object1::RefusesStagger | Object1::RefusesDown
			| Unholdable;
		if (Sequence.OnEntry(1, true))
		{
			bFistsOut = false;
			SetAnimation(0x4A);
		}
		if (AnimationEnded())
		{
			RocketWait = Parameters.Int(Parameter::RocketWait);
			EndAction(0);
		}
	}

	bool FOnyx::CounterStep(uint32 Level)
	{
		AttackId = SmashAttack;
		return AttackSequence(1.0f, Parameters.Float(Parameter::SmashSpeed), 0.5f, Level, 0x5C, 0x5F, 0x60,
			Parameters.Int(Parameter::SmashWind), -1, false);
	}
}
