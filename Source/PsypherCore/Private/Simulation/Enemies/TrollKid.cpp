#include "Simulation/Enemies/TrollKid.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** TROLLKID.*: its jump, its roll's bounces and first speeds, its far height. (Its own idle time and ranges are
		 * never read: it keeps the common enemy's.) */
		namespace Parameter
		{
			constexpr std::size_t JumpSpeedX = 0xECC, JumpSpeedY = 0xECD;
			constexpr std::size_t RollBounces = 0xECE, RollSpeedX = 0xECF, RollSpeedY = 0xED0;
			constexpr std::size_t FarHeight = 0xED5;
		}

		/** Its roll's attack; the share of its roll's first speed up it hops with; its animations' rate as it hops. */
		constexpr int32 RollAttack = 0x5B8;
		constexpr float HopShare = -0.8f, HopRate = 0.8f;

		/** Its animations by request (-1: none); 10000 by the word its making drew. */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10001, 0x25}, {10002, 5}, {10003, 4}, {10004, 6}, {10005, 7}, {10007, 9}, {10008, 8}, {10009, 10},
			{10010, 0xB}, {10016, 0x11}, {10017, 0x12}, {10018, 0x13}, {10019, 0x16}, {10020, 0x14}, {10021, 0x26},
			{10022, 0x27}, {10023, 0x28}, {10028, 0x29}, {10029, 0x2B}, {10030, 0x2A}, {10050, 0x23}, {10051, 0x24},
			{10058, 0x2C}, {10059, 0x2D}, {10060, 0x2E}, {10061, 0x23}, {10062, 3},
		};
	}

	FTrollKid::FTrollKid(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FTrollKid::MapAnimation(int32 Request)
	{
		if (Request == 10000)
		{
			return static_cast<int32>(Seed & 1u) + 1;
		}
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return Pose.Animation;
			}
		}
		return -1;
	}

	int32 FTrollKid::Choose(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Middle = Bounds[2], Long = Bounds[3];
		constexpr int32 Walk = ObjectAction::Walk, Jump = ObjectAction::Jump, Roll = TrollKidAction::Roll;
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		if (Middle <= Of.Gap)
		{
			if (Of.Gap < Long)
			{
				constexpr int32 Choices[] = {Walk, Jump};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			return Walk;
		}
		if (Parameters.Float(Parameter::FarHeight) <= Of.Height)
		{
			constexpr int32 Choices[] = {Roll, Jump, Walk};
			constexpr int32 Weights[] = {0x7FFF, 0x7FFF, 0x7FFF};
			return Combat::WeightedPick(Random, Choices, Weights, 0x17FFD);
		}
		constexpr int32 Choices[] = {Roll, Jump};
		constexpr int32 Weights[] = {0xE665, 0x1999};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
	}

	bool FTrollKid::ChooseAttacking()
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
		case ObjectAction::Jump:
			return OrderJump({Parameters.Float(Parameter::JumpSpeedX) * FacingX, -Parameters.Float(Parameter::JumpSpeedY)});
		case ObjectAction::Walk:
		{
			// A draw within its short range; within that range of its target, another between its middle and long.
			float Distance = Combat::RandomBetween(Random, 0.0f, Short);
			if (Measure.Gap <= Short)
			{
				Distance = Combat::RandomBetween(Random, Middle, Long);
			}
			return OrderWalk(Distance, *Target, false);
		}
		default:
			Request(static_cast<uint16>(Chosen));
			return true;
		}
	}

	void FTrollKid::ClassAction(uint16 Number)
	{
		if (Number == TrollKidAction::Roll && Roll(1, Parameters.Int(Parameter::RollBounces)))
		{
			EndAction(0);
		}
	}

	bool FTrollKid::Roll(uint32 Level, int32 Bounces)
	{
		constexpr uint32 Settle = 3;
		ObjectFlags[0] |= Object::NoPush;
		const uint16 Step = Sequence.Steps()[Level];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x17);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// A hop straight up, until it lands.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x18);
				SetVelocity({0.0f, Parameters.Float(Parameter::RollSpeedY) * HopShare});
			}
			AnimationRate = HopRate;
			ObjectFlags[0] |= Object::OwnMotion;
			if (Settle <= Sequence.Ages()[Level] && Grounded())
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x19);
			}
			return AnimationEnded();
		default:
			// Rolling at its target, bouncing off the ground; a wall turns it back.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x18);
				SetVelocity({Parameters.Float(Parameter::RollSpeedX) * FacingX, -Parameters.Float(Parameter::RollSpeedY)});
			}
			AttackId = RollAttack;
			ObjectFlags[0] |= Object::OwnMotion | Object::Repellable;
			if ((Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) != 0)
			{
				FacingX = -FacingX;
				VelocityX = -VelocityX;
			}
			if (Settle <= Sequence.Ages()[Level] && Grounded())
			{
				Sequence.SetStep(Level, Bounces <= Step - 2 ? 2 : static_cast<uint16>(Step + 1));
			}
			return false;
		}
	}
}
