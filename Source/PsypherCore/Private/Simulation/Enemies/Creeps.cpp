#include "Simulation/Enemies/Creeps.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** CREEPS.*: its idle, its dive's wait, its lashes' waits, its ranges and heights. */
		namespace Parameter
		{
			constexpr std::size_t Idle = 0xD54, DiveWait = 0xD55;
			constexpr std::size_t FrontLowWait = 0xD56, FrontHighWait = 0xD57, BackLowWait = 0xD58;
			constexpr std::size_t BackHighWait = 0xD59, OverheadWait = 0xD5A;
			constexpr std::size_t RangeNearest = 0xD5B, RangeShort = 0xD5C, RangeMiddle = 0xD5D, RangeLong = 0xD5E;
			constexpr std::size_t FarHeight = 0xD5F, LimitHeight = 0xD60;
		}

		/** Its lashes' attacks: ahead low and high, behind low and high, straight up. */
		constexpr int32 FrontLowAttack = 0x17B, FrontHighAttack = 0x17C, BackLowAttack = 0x17D, BackHighAttack = 0x17E;
		constexpr int32 OverheadAttack = 0x17F;
		constexpr uint32 StrikeEvent = 1u << 5;
		/** Its zone: straight above it, from 200 to 600 up. */
		constexpr std::array<float, 4> Above{-10.0f, -600.0f, 10.0f, -200.0f};

		/** Its animations by request in each of its three looks (-1: none). */
		struct FPose
		{
			int32 Request;
			std::array<int32, 3> Animation;
		};
		constexpr FPose Poses[] = {
			{10000, {6, 0x1E, 0x2A}}, {10001, {8, 0x20, 0x2C}}, {10030, {9, 9, 9}}, {10061, {7, 0x1F, 0x2B}},
			{10063, {5, 0x1D, 0x29}}, {20012, {0xB, 0x22, 0x2E}}, {20013, {10, 0x21, 0x2D}}, {20014, {0xB, 0x22, 0x2E}},
			{20015, {0x12, 0x23, 0x2F}}, {20016, {0x13, 0x13, 0x13}}, {20017, {0x14, 0x14, 0x14}},
			{20018, {0x15, 0x15, 0x15}}, {20019, {0x16, 0x16, 0x16}}, {20020, {0x17, 0x17, 0x17}},
			{20021, {0x18, 0x24, 0x30}}, {20022, {0x19, 0x25, 0x31}}, {20023, {0x1A, 0x26, 0x32}},
			{20024, {0x1B, 0x27, 0x33}}, {20025, {0x1C, 0x28, 0x34}},
		};

		/** Further off: nothing, or its dive. */
		constexpr int32 Afar[] = {-1, CreepsAction::Dive};
		constexpr int32 AfarWeights[] = {0xCCCC, 0x3333};
	}

	FCreeps::FCreeps(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// Its look by the word its making drew; then the factory's set-up, its height within a spread of none.
		Look = static_cast<int32>(Seed % 3u);
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FCreeps::MapAnimation(int32 Request)
	{
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return Pose.Animation[static_cast<std::size_t>(Look)];
			}
		}
		return -1;
	}

	std::array<float, 4> FCreeps::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	int32 FCreeps::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::Idle);
	}

	const std::array<float, 4>* FCreeps::Zone(int32 Index) const
	{
		return Index == 0 ? &Above : nullptr;
	}

	bool FCreeps::MayChooseAfter(uint16 Number) const
	{
		// Never straight after its readying; at once after its lash upward.
		if (Number == ObjectAction::Readied)
		{
			return false;
		}
		return Number == CreepsAction::Overhead || FRefinedEnemy::MayChooseAfter(Number);
	}

	bool FCreeps::ReadiedStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Made by another body (Odette's summoning), it rises into its pose before it is ready.
			if ((Sequence.OnEntry(Level, true) && MakerType == -1) || PlayToEnd(Level + 1, 20012))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			return true;
		default:
			return false;
		}
	}

	int32 FCreeps::Choose(const FTargetMeasure& Of)
	{
		using namespace CreepsAction;
		if (TargetInZone(Engaged, 0))
		{
			return Overhead;
		}
		const float Short = Ranges()[1];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		if (Short <= Of.Gap)
		{
			return Combat::WeightedPick(Random, Afar, AfarWeights, 0xFFFF);
		}
		// Near: low below its far height, high up to its limit, else nothing; ahead or behind it.
		if (Of.Height < Far)
		{
			return Of.bBehind ? BackLow : FrontLow;
		}
		if (Of.Height < Limit)
		{
			return Of.bBehind ? BackHigh : FrontHigh;
		}
		return -1;
	}

	bool FCreeps::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const int32 Chosen = Choose(MeasureTarget(*Target));
		if (Chosen == -1)
		{
			return false;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	bool FCreeps::PlayRise()
	{
		if (Sequence.OnEntry(0, true))
		{
			// Beside its target, a distance between its short and long ranges to a side drawn, at its height.
			std::array<float, 2> Place = Body.Motion.Position;
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				const auto Bounds = Ranges();
				float Distance = Combat::RandomBetween(Random, Bounds[1], Bounds[3]);
				const auto& There = Engaged->Body.Motion.Position;
				if ((Random.Next() & 1u) == 0)
				{
					Distance = -Distance;
				}
				Place = {NearerX(Body.Motion.Position[0], Distance + There[0]), There[1]};
			}
			Body.Motion.Position = Place;
		}
		return Emerge(1, 20014, -1, 0, true);
	}

	bool FCreeps::PlayLash(uint32 Level, int32 Strike, int32 Recovery, int32 Frames, int32 Attack)
	{
		const auto Next = [this, Level] { Sequence.SetStep(Level, static_cast<uint16>(Sequence.Steps()[Level] + 1)); };
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its wind-up until it loops or strikes, then held its frames.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20015);
			}
			if (BodySprite.MainTrackTurnedBack() || (BodyEvents.Flags & StrikeEvent) != 0)
			{
				Next();
			}
			return false;
		case 1:
			if (static_cast<uint32>(Frames) < Sequence.Ages()[Level])
			{
				Next();
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Strike);
			}
			AttackId = Attack;
			ObjectFlags[0] |= Object::NoPush;
			if ((BodyEvents.Flags & StrikeEvent) != 0)
			{
				Next();
			}
			return false;
		case 3:
			if (AnimationEnded())
			{
				Next();
			}
			return false;
		case 4:
			return PlayToEnd(Level + 1, Recovery);
		default:
			return false;
		}
	}

	void FCreeps::ClassAction(uint16 Number)
	{
		using namespace CreepsAction;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case Dive:
			if (Burrow(Level, 20013, static_cast<int32>(Parameters.Float(Parameter::DiveWait))))
			{
				Request(Rise);
			}
			return;
		case Rise:
			bDone = PlayRise();
			break;
		case FrontLow:
			bDone = PlayLash(Level, 20016, 20021, Parameters.Int(Parameter::FrontLowWait), FrontLowAttack);
			break;
		case FrontHigh:
			bDone = PlayLash(Level, 20017, 20022, Parameters.Int(Parameter::FrontHighWait), FrontHighAttack);
			break;
		case BackLow:
			bDone = PlayLash(Level, 20020, 20025, Parameters.Int(Parameter::BackLowWait), BackLowAttack);
			break;
		case BackHigh:
			bDone = PlayLash(Level, 20019, 20024, Parameters.Int(Parameter::BackHighWait), BackHighAttack);
			break;
		case Overhead:
			bDone = PlayLash(Level, 20018, 20023, Parameters.Int(Parameter::OverheadWait), OverheadAttack);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}
}
