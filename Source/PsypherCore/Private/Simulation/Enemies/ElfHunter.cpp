#include "Simulation/Enemies/ElfHunter.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/FloatingElfAnimations.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0xC73;
			/** Its walk and run: speed, acceleration and deceleration each; the distance from which it runs. */
			constexpr std::size_t WalkSpeed = 0xC74, RunSpeed = 0xC77, RunFrom = 0xC7A;
			/** The height it floats at above the floor, and the spread either way it is given. */
			constexpr std::size_t FloatHeight = 0xC7B, FloatSpread = 0xC7C;
			/** Its aimed arrow: the frames it holds its draw, and after which it looses without aiming further. */
			constexpr std::size_t ArrowHold = 0xC7D, ArrowAimLimit = 0xC7E;
			/** Its power arrow: the frames it gathers and holds; its drift to its aim's height. */
			constexpr std::size_t PowerGather = 0xC7F, PowerDrift = 0xC80, PowerHold = 0xC83;
			/** Its rain of arrows: the frames it holds, how many arrows, the angle between them, their gravity. */
			constexpr std::size_t RainHold = 0xC84, RainCount = 0xC85, RainAngle = 0xC86, RainGravity = 0xC87;
			/** Its wave arrow: the frames it gathers. */
			constexpr std::size_t WaveGather = 0xC88;
			/** Its kick: the animation's rate, the speed it leaps back at and loses, then holds and loses. */
			constexpr std::size_t KickRate = 0xC8A, KickSpeed = 0xC8B, KickDeceleration = 0xC8C;
			constexpr std::size_t KickHoldSpeed = 0xC8D, KickHoldDeceleration = 0xC8E;
			/** Its somersault: the animation's rate, the speeds of its three parts and how each slows. */
			constexpr std::size_t SomersaultRate = 0xC8F, SomersaultStart = 0xC90, SomersaultFirst = 0xC92;
			constexpr std::size_t SomersaultHoldSlowing = 0xC94, SomersaultEndSlowing = 0xC96;
			/** Its nearest, short, middle and long ranges, and the height it counts as out of reach. */
			constexpr std::size_t RangeNearest = 0xC98, RangeShort = 0xC99, RangeMiddle = 0xC9A, RangeLong = 0xC9B;
			constexpr std::size_t LimitHeight = 0xC9D;
		}

		/** Its attacks' numbers: the kick's and the somersault's. */
		constexpr int32 KickAttack = 0x1A8, SomersaultAttack = 0x1A9;

		/** Its aiming poses (31-42, from high to low), and for each the wind-up, active and recovery of its loosing. */
		constexpr int32 FirstAim = 31;
		constexpr int32 AimWindUp[] = {31, 31, 35, 31, 35, 38, 35, 38, 41, 38, 41, 41};
		constexpr int32 AimActive[] = {43, 43, 45, 43, 45, 47, 45, 47, 49, 47, 49, 49};
		constexpr int32 AimRecovery[] = {44, 44, 46, 44, 46, 48, 46, 48, 50, 48, 50, 50};

		/** Its other poses: raising the bow, the level aim, the power arrow's, the rain's and the wave arrow's. */
		constexpr int32 RaiseBow = 30, LevelAim = 38;
		constexpr int32 PowerRaise = 61, PowerWindUp = 62, PowerActive = 63, PowerRecovery = 64;
		constexpr int32 RainRaise = 65, RainWindUp = 66, RainActive = 67, RainRecovery = 68;
		constexpr int32 WaveRaise = 69, WaveWindUp = 70, WaveActive = 71, WaveRecovery = 72;
		constexpr int32 KickStart = 79, KickActive = 80, KickRecovery = 81;
		constexpr int32 SomersaultStartPose = 75, SomersaultFirstPose = 76, SomersaultEndPose = 77;
	}

	FElfHunter::FElfHunter(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within its spread.
		const float Spread = Parameters.Float(Parameter::FloatSpread);
		Height = Parameters.Float(Parameter::FloatHeight) + Combat::RandomBetween(Random, -Spread, Spread);
	}

	int32 FElfHunter::MapAnimation(int32 Request)
	{
		return FloatingElfAnimation(Request);
	}

	int32 FElfHunter::ChoosePart(int32 StageLevel) const
	{
		return StageLevel < 3 ? 1 : (StageLevel < 5 ? 2 : 0);
	}

	int32 FElfHunter::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleFrames));
	}

	std::array<float, 4> FElfHunter::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	float FElfHunter::RunFrom() const
	{
		return Parameters.Float(Parameter::RunFrom);
	}

	FMoveSpeeds FElfHunter::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::WalkSpeed), Parameters.Float(Parameter::WalkSpeed + 1),
			Parameters.Float(Parameter::WalkSpeed + 2)};
	}

	FMoveSpeeds FElfHunter::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::RunSpeed), Parameters.Float(Parameter::RunSpeed + 1),
			Parameters.Float(Parameter::RunSpeed + 2)};
	}

	const std::array<float, 4>* FElfHunter::Zone(int32 Index) const
	{
		return 0 <= Index && Index < 6 ? &HunterZone(Index) : nullptr;
	}

	void FElfHunter::DressShot(int32 Kind, FShotLook& Look)
	{
		// Its arrows are drawn from its own body's animations; each lies where it lands and fades.
		switch (Kind)
		{
		case ElfHunterShot::Arrow:
		case ElfHunterShot::RainArrow:
			Look.Poses[3] = 56;
			break;
		case ElfHunterShot::PowerArrow:
		case ElfHunterShot::WaveArrow:
			Look.Poses[3] = 59;
			break;
		default:
			return;
		}
		Look.Animations = &Animations;
		Look.Poses[5] = 58;
		Look.Poses[6] = 57;
		Look.Poses[7] = 57;
		if (Kind == ElfHunterShot::RainArrow)
		{
			Look.Gravity = Parameters.Float(Parameter::RainGravity);
		}
	}

	int32 FElfHunter::Choose(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Limit = Parameters.Float(Parameter::LimitHeight);
		if (Of.Below <= 0.0f || Of.bBehind)
		{
			if (Of.bBehind)
			{
				return ObjectAction::Turn;
			}
		}
		else if (30.0f < std::fabs(HeightAboveFloor() - Height))
		{
			return EnemyAction::FloatToHeight;
		}
		const auto Chance = [this](uint32 Percent) { return Random.Next() % 100u < Percent; };
		if (Part != 1)
		{
			if (TargetInZone(Target, 3) && Chance(60))
			{
				return ElfHunterAction::WaveArrow;
			}
			if (Part != 1)
			{
				const bool bReach = Of.Gap < Long && Of.Height < Limit;
				if (Middle < Of.Gap && bReach && Chance(30))
				{
					return ElfHunterAction::ArrowRain;
				}
				const bool bLate = static_cast<uint32>(Part - 1) > 1u;
				if (bLate && Short < Of.Gap && bReach && Chance(30))
				{
					return ElfHunterAction::PowerArrow;
				}
				if (bLate && TargetInZone(Target, 4) && Chance(30))
				{
					return ElfHunterAction::Somersault;
				}
			}
		}
		if (TargetInZone(Target, 5) && Chance(50))
		{
			return ElfHunterAction::Kick;
		}
		if (Short <= Of.Gap)
		{
			return Of.Gap < Long && Of.Height < Limit ? ElfHunterAction::AimedArrow : ObjectAction::Walk;
		}
		if (Limit <= Of.Height)
		{
			constexpr int32 Choices[] = {ObjectAction::Walk, 19};
			constexpr int32 Weights[] = {0x9999, 0x6666};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		constexpr int32 Choices[] = {ElfHunterAction::AimedArrow, 19};
		constexpr int32 Weights[] = {0xCCCC, 0x3333};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
	}

	bool FElfHunter::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// Close, it backs away to between its middle and long ranges; far, it closes to between its short and
			// middle ranges; between them it goes up to the target.
			float Distance = 0.0f;
			if (Measure.Gap <= Short)
			{
				Distance = Combat::RandomBetween(Random, Middle, Long);
			}
			else if (Long <= Measure.Gap)
			{
				Distance = Combat::RandomBetween(Random, Short, Middle);
			}
			return OrderWalk(Distance, *Target, false);
		}
		case ElfHunterAction::AimedArrow:
			AimPoint = Target->DamageCentre();
			break;
		case ElfHunterAction::PowerArrow:
			AimPoint = Target->Body.Motion.Position;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FElfHunter::ClassAction(uint16 Number)
	{
		bool bDone = false;
		switch (Number)
		{
		case ElfHunterAction::AimedArrow:
			bDone = AimedArrowAction();
			break;
		case ElfHunterAction::PowerArrow:
			bDone = PowerArrowAction();
			break;
		case ElfHunterAction::ArrowRain:
			bDone = ArrowRainAction();
			break;
		case ElfHunterAction::WaveArrow:
			bDone = WaveArrowAction();
			break;
		case ElfHunterAction::Kick:
			AttackId = KickAttack;
			bDone = KickAction();
			break;
		case ElfHunterAction::Somersault:
			AttackId = SomersaultAttack;
			bDone = SomersaultAction();
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FElfHunter::AimedArrowAction()
	{
		const bool bTargetable = Engaged != nullptr && Engaged->CanBeTargeted();
		if (bTargetable)
		{
			AimPoint = Engaged->DamageCentre();
		}
		const bool bHold = static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::ArrowAimLimit)))
			< Sequence.Ages()[0] || !bTargetable;
		const bool bDone = Aim(1, bHold);
		if (bDone)
		{
			EndAction(0);
		}
		if (ShotPointPosed())
		{
			// A way is drawn for it before the bow's own aim is read.
			std::array<float, 2> Start = Body.Motion.Position;
			std::array<float, 2> Way{1.0f, Combat::RandomBetween(Random, -0.5f, -1.5f)};
			if (AimAlongBox(3, 0, 3, Way, Start))
			{
				LaunchShot(ElfHunterShot::Arrow, Start, Way);
			}
		}
		return false;
	}

	bool FElfHunter::Aim(uint32 Level, bool bHold)
	{
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, RaiseBow))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(LevelAim);
			}
			if (!AnimationEnded() && !BodySprite.MainTrackTurnedBack())
			{
				return false;
			}
			const int32 Current = BodySprite.Animation;
			const bool bAway = NotFacing(Engaged);
			const bool bHigh = TargetInZone(Engaged, 0);
			bool bFar = TargetInZone(Engaged, 1);
			if (!bFar && Engaged != nullptr && Engaged->CanBeTargeted())
			{
				const float X = Body.Motion.Position[0];
				const float Across = std::fabs(X - NearerX(X, Engaged->Body.Motion.Position[0]));
				bFar = !bAway && Parameters.Float(Parameter::RangeShort) < Across;
			}
			const bool bLevel = TargetInZone(Engaged, 2), bLow = TargetInZone(Engaged, 3);
			int32 Next = Current;
			bool bOnTarget = false;
			switch (Current)
			{
			case 31:
			case 34:
				if (bAway)
				{
					Next = 32;
					break;
				}
				if (bFar || bLevel || bLow)
				{
					Next = 33;
				}
				bOnTarget = bHigh && !(bFar || bLevel || bLow);
				break;
			case 32:
				Next = 31;
				break;
			case 33:
			case 35:
			case 37:
				if (bLevel || bLow)
				{
					Next = 36;
					break;
				}
				if (bAway || bHigh)
				{
					Next = 34;
				}
				bOnTarget = !(bAway || bHigh) && bFar;
				break;
			case 36:
			case 38:
			case 40:
			{
				const bool bTurnDown = bAway || bLow;
				Next = bTurnDown ? 39 : Current;
				if (!bLevel && !bTurnDown)
				{
					Next = bHigh || bFar ? 37 : Current;
					break;
				}
				bOnTarget = !bTurnDown;
				break;
			}
			case 39:
			case 41:
				Next = bLow ? Current : 42;
				bOnTarget = bLow;
				if (!bAway && !bLow)
				{
					Next = bHigh || bFar || bLevel ? 40 : Current;
					bOnTarget = false;
				}
				break;
			case 42:
				Next = 41;
				break;
			default:
				break;
			}
			if (bOnTarget || bHold)
			{
				Sequence.SetStep(Level, 2);
				return false;
			}
			if (Next != Current)
			{
				if (Next == 32 || Next == 42)
				{
					FacingX = -FacingX;
				}
				ChangeAnimation(Next);
			}
			return false;
		}
		case 2:
		{
			const int32 Current = BodySprite.Animation;
			const uint32 Pose = static_cast<uint32>(Current - FirstAim);
			const bool bAiming = Pose < 12;
			return AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, bAiming ? AimWindUp[Pose] : LevelAim,
				bAiming ? AimActive[Pose] : 47, bAiming ? AimRecovery[Pose] : 48,
				static_cast<int32>(Parameters.Float(Parameter::ArrowHold)), -1, false);
		}
		default:
			return false;
		}
	}

	bool FElfHunter::PowerArrowAction()
	{
		ObjectFlags[1] |= Object1::Weightless;
		MovePoint = {Body.Motion.Position[0], AimPoint[1]};
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, PowerRaise))
			{
				Sequence.SetStep(Level, 1);
			}
			SteerMove({Parameters.Float(Parameter::PowerDrift), Parameters.Float(Parameter::PowerDrift + 1),
				Parameters.Float(Parameter::PowerDrift + 2)}, true, false);
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			bDone = SecondSequence(1.0f, 1.0f, 0.0f, 0.5f, Level + 1, PowerWindUp, PowerActive, PowerRecovery,
				static_cast<int32>(Parameters.Float(Parameter::PowerGather)),
				static_cast<int32>(Parameters.Float(Parameter::PowerHold)));
			break;
		default:
			break;
		}
		if (bDone)
		{
			EndAction(0);
		}
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Start = BoxCorner(3, 0))
			{
				LaunchShot(ElfHunterShot::PowerArrow, *Start, {FacingX, 0.0f});
			}
		}
		return false;
	}

	bool FElfHunter::ArrowRainAction()
	{
		ObjectFlags[1] |= Object1::Weightless;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, RainRaise))
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, RainWindUp, RainActive, RainRecovery,
				static_cast<int32>(Parameters.Float(Parameter::RainHold)), -1, false);
			break;
		default:
			break;
		}
		if (bDone)
		{
			EndAction(0);
		}
		if (ShotPointPosed())
		{
			std::array<float, 2> Start = Body.Motion.Position;
			std::array<float, 2> Way{1.0f, -1.0f};
			if (AimAlongBox(3, 0, 3, Way, Start))
			{
				// A fan of arrows, each turned a further angle the way it faces.
				const int32 Count = static_cast<int32>(Parameters.Float(Parameter::RainCount));
				const auto Quarter = GameQuarterSine();
				for (int32 Index = 0; Index < Count; ++Index)
				{
					std::array<float, 2> Turned = Way;
					const float Degrees = static_cast<float>(Index) * Parameters.Float(Parameter::RainAngle) * FacingX;
					Simulation::TurnPoint(Quarter, Degrees * 0.017453292f, Turned[0], Turned[1]);
					LaunchShot(ElfHunterShot::RainArrow, Start, Turned);
				}
			}
		}
		return false;
	}

	bool FElfHunter::WaveArrowAction()
	{
		ObjectFlags[1] |= Object1::Weightless;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, WaveRaise))
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			bDone = SecondSequence(1.0f, 1.0f, 0.0f, 0.5f, Level + 1, WaveWindUp, WaveActive, WaveRecovery,
				static_cast<int32>(Parameters.Float(Parameter::WaveGather)), 0);
			break;
		default:
			break;
		}
		if (bDone)
		{
			EndAction(0);
		}
		if (ShotPointPosed())
		{
			std::array<float, 2> Start = Body.Motion.Position;
			std::array<float, 2> Way{1.0f, -1.0f};
			if (AimAlongBox(3, 0, 3, Way, Start))
			{
				LaunchShot(ElfHunterShot::WaveArrow, Start, Way);
			}
		}
		return false;
	}

	bool FElfHunter::KickAction()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(KickStart);
				VelocityX = -(Parameters.Float(Parameter::KickSpeed) * FacingX);
				Body.Ground.VerticalVelocity = 0.0f;
			}
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::KickDeceleration));
			AnimationRate = Parameters.Float(Parameter::KickRate);
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			ObjectFlags[1] |= Object1::Weightless;
			if (!AttackSequence(1.0f, Parameters.Float(Parameter::KickHoldSpeed),
				Parameters.Float(Parameter::KickHoldDeceleration), Level + 1, -1, KickActive, KickRecovery, -1, -1,
				false))
			{
				return false;
			}
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			return true;
		default:
			return false;
		}
	}

	bool FElfHunter::SomersaultAction()
	{
		constexpr uint32 Level = 1;
		float& Rising = Body.Ground.VerticalVelocity;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(SomersaultStartPose);
				VelocityX = Parameters.Float(Parameter::SomersaultStart) * FacingX;
				Rising = Parameters.Float(Parameter::SomersaultStart + 1);
			}
			AnimationRate = Parameters.Float(Parameter::SomersaultRate);
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(SomersaultFirstPose);
				VelocityX = Parameters.Float(Parameter::SomersaultFirst) * FacingX;
				Rising = -Parameters.Float(Parameter::SomersaultFirst + 1);
			}
			ObjectFlags[0] |= Object::NoPush;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SomersaultHoldSlowing));
			Rising = Ease(Rising, Parameters.Float(Parameter::SomersaultHoldSlowing + 1));
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(SomersaultEndPose);
			}
			ObjectFlags[0] |= Object::NoPush;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SomersaultEndSlowing));
			Rising = Ease(Rising, Parameters.Float(Parameter::SomersaultEndSlowing + 1));
			if (!AnimationEnded())
			{
				return false;
			}
			VelocityX = 0.0f;
			Rising = 0.0f;
			return true;
		default:
			return false;
		}
	}
}
