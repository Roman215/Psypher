#include "Simulation/Enemies/ElfKnight.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{

		namespace Parameter
		{
			/** Its nearest, short, middle and long ranges, and the height it counts as far above. */
			constexpr std::size_t RangeNearest = 0xCAF, RangeShort = 0xCB0, RangeMiddle = 0xCB1, RangeLong = 0xCB2;
			constexpr std::size_t FarHeight = 0xCB3;
			/** Its run: speed, acceleration and deceleration. */
			constexpr std::size_t RunSpeed = 0xC9E, RunAcceleration = 0xC9F, RunDeceleration = 0xCA0;
			/** The seconds between its shouts. */
			constexpr std::size_t ShoutInterval = 0xCC0;
			/** Its slashes' speed and deceleration; the leader's. */
			constexpr std::size_t SlashSpeed = 0xCA6, SlashDeceleration = 0xCA7;
			constexpr std::size_t LeaderSlashSpeed = 0xCBA, LeaderSlashDeceleration = 0xCBB;
			/** Its rolling slash's wind-up rate, speed and deceleration; the leader's speed and deceleration. */
			constexpr std::size_t RollSlashRate = 0xCAB, RollSlashSpeed = 0xCAC, RollSlashDeceleration = 0xCAD;
			constexpr std::size_t LeaderRollSlashSpeed = 0xCBE, LeaderRollSlashDeceleration = 0xCBF;
			/** An enemy's idle before it chooses again. */
			constexpr std::size_t IdleFrames = 0x9D5;
		}

		/** Its shout's pose, and the pose it ends on. */
		constexpr int32 ShoutPose = 119, ShoutEndPose = 120;

		/** The knight's animations by request: the common poses its body plays, the other variants' and variant 1's. */
		struct FKnightPose
		{
			int32 Request, Pose, LeaderPose;
		};
		constexpr FKnightPose KnightAnimations[] = {
			{10000, 0, 2}, {10001, 0x56, 0x57}, {10002, 0x30, 0x34}, {10003, 0x2F, 0x33}, {10004, 0x31, 0x35},
			{10005, 0x32, 0x36}, {10007, 0x38, 0x3C}, {10008, 0x37, 0x3B}, {10009, 0x39, 0x3D}, {10010, 0x3A, 0x3E},
			{10012, 0x20, 0x24}, {10013, 0x1F, 0x23}, {10014, 0x21, 0x25}, {10015, 0x22, 0x26}, {10016, 0x3F, 0x40},
			{10017, 0x41, 0x41}, {10018, 0x42, 0x42}, {10019, 0x46, 0x46}, {10020, 0x43, 0x44}, {10031, 0x4E, 0x4E},
			{10032, 0x4F, 0x4F}, {10033, 0x50, 0x50}, {10034, 0x55, 0x55}, {10035, 0x51, 0x51}, {10036, 0x52, 0x52},
			{10038, 0x53, 0x53}, {10039, 0x54, 0x54}, {10046, 0x1A, 0x1B}, {10047, 0x1C, 0x1C}, {10048, 0x1D, 0x1E},
			{10050, 0x6B, 0x6B}, {10058, 0x47, 0x48}, {10059, 0x49, 0x49}, {10060, 0x4A, 0x4B}, {10061, 0x6B, 0x6B},
			{10062, 1, 3},
		};
	}

	FElfKnight::FElfKnight(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// Its shout's first wait, a whole number of frames from 120 to 299.
		ShoutTimer = static_cast<int32>(Random.Next() % 180u) + 120;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FElfKnight::MapAnimation(int32 Request)
	{
		// Its down and death poses by the word drawn as it was made: one of two, or (its death) of three.
		const int32 Odd = static_cast<int32>(Seed & 1u);
		switch (Request)
		{
		case 10021: return (Odd << 2) ^ 0x5C;
		case 10022: return (Odd << 2) ^ 0x5D;
		case 10023: return (Odd << 2) ^ 0x5E;
		case 10028: return (Odd << 2) ^ 0x5F;
		case 10029: return Odd ^ 0x61;
		case 10030:
		{
			const uint32 Third = Seed % 3u;
			return Third == 1u ? 0x64 : (Third == 2u ? 0x66 : 0x62);
		}
		default:
			break;
		}
		for (const FKnightPose& Pose : KnightAnimations)
		{
			if (Pose.Request == Request)
			{
				return Variant == 1 ? Pose.LeaderPose : Pose.Pose;
			}
		}
		return -1;
	}

	int32 FElfKnight::ChoosePart(int32 StageLevel) const
	{
		// The still variants play parts 2 and 3; the others the first part on the early stages.
		switch (Variant)
		{
		case 2:
		case 4:
			return 2;
		case 3:
		case 5:
			return 3;
		default:
			return StageLevel < 3 ? 1 : 0;
		}
	}

	int32 FElfKnight::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		// Variants 3 and 5 idle no longer than the floor.
		return Variant == 3 || Variant == 5 ? 0 : static_cast<int32>(Parameters.Float(Parameter::IdleFrames));
	}

	bool FElfKnight::MayChooseAfter(uint16 Number) const
	{
		// Part 2 chooses only after an idle; the others also after its guarded step and quick move.
		if (Part == 2)
		{
			return Number == ObjectAction::Idle;
		}
		return FRefinedEnemy::MayChooseAfter(Number) || (Number & 0xFFFEu) == ElfKnightAction::GuardedStep;
	}

	std::array<float, 4> FElfKnight::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FElfKnight::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::RunSpeed), Parameters.Float(Parameter::RunAcceleration),
			Parameters.Float(Parameter::RunDeceleration)};
	}

	bool FElfKnight::GuardsHeldBack() const
	{
		// Parts 1-3 never guard while held back.
		return static_cast<uint32>(Part - 1) > 2u;
	}

	bool FElfKnight::LowersGuard(uint32 Frames)
	{
		// Part 3 keeps its guard while its target stays in front of it.
		if (Part == 3)
		{
			if (Engaged == nullptr || !Engaged->CanBeTargeted())
			{
				return false;
			}
			const float Side = SideOf(Body.Motion.Position[0], Engaged->Body.Motion.Position[0]);
			return !((0.0f < Side && 0.0f < FacingX) || (Side < 0.0f && FacingX < 0.0f));
		}
		return FRefinedEnemy::LowersGuard(Frames);
	}

	int32 FElfKnight::Choose(const FTargetMeasure& Of)
	{
		const float Short = Parameters.Float(Parameter::RangeShort);
		const float Middle = Parameters.Float(Parameter::RangeMiddle);
		const float Far = Parameters.Float(Parameter::FarHeight);
		// In parts 1-3 it never rolls in.
		const bool bRolls = static_cast<uint32>(Part - 1) > 2u;
		const bool bClose = Of.Gap < Short;
		const bool bHigh = Far <= Of.Height;
		if (Of.bBehind)
		{
			if (bRolls && bClose && !bHigh && Random.Next() % 100u < 10u)
			{
				return ElfKnightAction::RollingSlash;
			}
			return ObjectAction::Turn;
		}
		if (bRolls && bClose && !bHigh && Random.Next() % 100u < 10u)
		{
			return ElfKnightAction::RollingSlash;
		}
		if ((Part & ~1) != 2)
		{
			// A step back on guard: often when close and high, sometimes when close or in the middle and low.
			uint32 Chance = 0;
			if (bClose)
			{
				Chance = bHigh ? 30u : 10u;
			}
			else if (Of.Gap < Middle && !bHigh)
			{
				Chance = 10u;
			}
			if (Chance != 0 && Random.Next() % 100u < Chance)
			{
				return ElfKnightAction::GuardedStep;
			}
		}
		if (!bClose)
		{
			if (Of.Gap < Middle)
			{
				constexpr int32 Choices[] = {ObjectAction::Walk, ObjectAction::Guard};
				constexpr int32 Weights[] = {0xB332, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xE665);
			}
			constexpr int32 Choices[] = {ObjectAction::Walk, -1};
			constexpr int32 Weights[] = {0xCCCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (bHigh)
		{
			constexpr int32 Choices[] = {-1, ObjectAction::Guard};
			constexpr int32 Weights[] = {0xB332, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xE665);
		}
		constexpr int32 Choices[] = {ElfKnightAction::Slash, ElfKnightAction::SecondSlash, ObjectAction::Guard};
		constexpr int32 Weights[] = {0x4CCC, 0x7FFF, 0x1999};
		return Combat::WeightedPick(Random, Choices, Weights, 0xE664);
	}

	int32 FElfKnight::ChooseStill(const FTargetMeasure& Of)
	{
		if (Variant == 3 || Variant == 5)
		{
			return Of.bBehind ? ObjectAction::Turn : ObjectAction::Guard;
		}
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		if (Parameters.Float(Parameter::RangeShort) <= Of.Gap)
		{
			constexpr int32 Choices[] = {ObjectAction::Walk, -1};
			constexpr int32 Weights[] = {0xCCCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (Of.Height < Parameters.Float(Parameter::FarHeight))
		{
			constexpr int32 Choices[] = {ElfKnightAction::Slash, ElfKnightAction::SecondSlash, -1};
			constexpr int32 Weights[] = {0x4CCC, 0x7FFF, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		return -1;
	}

	bool FElfKnight::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = static_cast<uint32>(Variant - 2) < 4u ? ChooseStill(Measure) : Choose(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// Close, it walks out to between its short and middle ranges; far, to within its short range; between
			// them, up to the target.
			float Distance = 0.0f;
			if (Measure.Gap <= Short)
			{
				Distance = Combat::RandomBetween(Random, Short, Middle);
			}
			else if (Middle <= Measure.Gap)
			{
				Distance = Combat::RandomBetween(Random, 0.0f, Short);
			}
			return OrderWalk(Distance, *Target, false);
		}
		case ElfKnightAction::GuardedStep:
			FacingX = Measure.Side;
			return OrderGuardedMove(Combat::RandomBetween(Random, Short, Long), 1.0f, 1.0f, *Target,
				ElfKnightAction::GuardedStep);
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	bool FElfKnight::ChooseHeldBack()
	{
		const uint16 Ended = Action();
		if (HoldBack())
		{
			return true;
		}
		if (!MayShout(Ended))
		{
			return false;
		}
		Request(ElfKnightAction::Shout);
		return true;
	}

	bool FElfKnight::MayShout(uint16 Ended)
	{
		if (Ended == ElfKnightAction::Shout || (Body.Motion.ContactFlags & Contact::OutOfView) != 0 || ShoutTimer != 0
			|| 20u <= Random.Next() % 100u)
		{
			return false;
		}
		// Not while two other knights still wait to shout again.
		if (Objects != nullptr)
		{
			int32 Waiting = 0;
			for (const FRefinedObject* Other : Objects->Objects())
			{
				if (Other == this || Other->ObjectType != Type)
				{
					continue;
				}
				Waiting += static_cast<const FElfKnight*>(Other)->ShoutTimer != 0 ? 1 : 0;
				if (1 < Waiting)
				{
					return false;
				}
			}
		}
		return true;
	}

	void FElfKnight::AfterStep()
	{
		if (Action() != ElfKnightAction::Shout && 0 < ShoutTimer)
		{
			--ShoutTimer;
		}
	}

	bool FElfKnight::ShoutAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			ShoutTimer = static_cast<int32>(static_cast<float>(Parameters.Int(Parameter::ShoutInterval)) * 60.0f);
		}
		switch (Sequence.Steps()[1])
		{
		case 0:
			ChangeAnimation(ShoutPose);
			if (BodySprite.MainTrackTurnedBack() && 72 < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(2, true))
			{
				ChangeAnimation(ShoutEndPose);
			}
			return AnimationEnded() || BodySprite.MainTrackTurnedBack();
		default:
			return false;
		}
	}

	void FElfKnight::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case ElfKnightAction::GuardedStep:
			ObjectFlags[0] |= Object::Guarding;
			if (WalkStep(1))
			{
				Request(ObjectAction::Guard);
			}
			break;
		case ElfKnightAction::Slash:
			if (SlashAction(0x1AB, 6, 7, Variant == 1 ? 9 : 8))
			{
				EndAction(0);
			}
			break;
		case ElfKnightAction::SecondSlash:
			if (SlashAction(0x1AC, Variant == 1 ? 11 : 10, 13, Variant == 1 ? 15 : 14))
			{
				EndAction(0);
			}
			break;
		case ElfKnightAction::RollingSlash:
			AttackId = 0x1AE;
			if (RollingSlash(1))
			{
				EndAction(0);
			}
			break;
		case ElfKnightAction::Shout:
			if (ShoutAction())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	bool FElfKnight::SlashAction(int32 Attack, int32 WindUp, int32 Active, int32 Recovery)
	{
		AttackId = Attack;
		const bool bLeader = Variant == 1;
		return AttackSequence(1.0f, Parameters.Float(bLeader ? Parameter::LeaderSlashSpeed : Parameter::SlashSpeed),
			Parameters.Float(bLeader ? Parameter::LeaderSlashDeceleration : Parameter::SlashDeceleration), 1,
			WindUp, Active, Recovery, -1, -1, false);
	}

	bool FElfKnight::RollingSlash(uint32 Level)
	{
		const bool bLeader = Variant == 1;
		const float Speed = NotFacing(Engaged)
			? 0.0f
			: Parameters.Float(bLeader ? Parameter::LeaderRollSlashSpeed : Parameter::RollSlashSpeed);
		return AttackSequence(Parameters.Float(Parameter::RollSlashRate), Speed,
			Parameters.Float(bLeader ? Parameter::LeaderRollSlashDeceleration : Parameter::RollSlashDeceleration),
			Level, bLeader ? 0x1B : 0x1A, 0x1C, bLeader ? 0x1E : 0x1D, -1, -1, false);
	}

	bool FElfKnight::CounterStep(uint32 Level)
	{
		AttackId = CounterAttack();
		return RollingSlash(Level);
	}
}
