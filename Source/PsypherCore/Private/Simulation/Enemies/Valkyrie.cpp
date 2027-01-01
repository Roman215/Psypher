#include "Simulation/Enemies/Valkyrie.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** VALKYRIE.*: its speeds, its glide attack, its slashes, thrust and swings, its ranges, its leader's own. */
		namespace Parameter
		{
			constexpr std::size_t MoveSpeed = 0x13F8, DashSpeed = 0x13F9, DashAcceleration = 0x13FA;
			constexpr std::size_t DashDeceleration = 0x13FB, AvoidSpeed = 0x13FC, AvoidDeceleration = 0x13FD;
			constexpr std::size_t GlideOffset = 0x13FE, GlideRise = 0x13FF, GlideRiseSlowing = 0x1400, GlideFall = 0x1401;
			constexpr std::size_t SlashSpeed = 0x1402, SlashDeceleration = 0x1403;
			constexpr std::size_t ThrustSpeed = 0x1404, ThrustDeceleration = 0x1405;
			constexpr std::size_t SwingSpeedX = 0x1406, SwingSpeedY = 0x1407;
			constexpr std::size_t BashWindUp = 0x1413, BashSpeed = 0x1414, BashDeceleration = 0x1415;
			constexpr std::size_t RiseUpSpeedX = 0x1408, RiseUpSpeedY = 0x1409;
			constexpr std::size_t AirSlashStart = 0x140A, AirSlashSpeedX = 0x140B, AirSlashSpeedY = 0x140C;
			constexpr std::size_t JumpSlashPace = 0x140D, JumpSlashRise = 0x140E, SwingLeapPace = 0x140F;
			constexpr std::size_t ComboDiveRate = 0x1411, ComboDiveRise = 0x1412;
			constexpr std::size_t RangeNearest = 0x1416, RangeShort = 0x1417, RangeMiddle = 0x1418, RangeLong = 0x1419;
			constexpr std::size_t FarHeight = 0x141A, LimitHeight = 0x141B;
			constexpr std::size_t LeaderIdle = 0x141C, LeaderDashSpeed = 0x141D, LeaderDashAcceleration = 0x141E;
			constexpr std::size_t LeaderDashDeceleration = 0x141F, FlownGlideFall = 0x1428;
		}

		/** Its attacks: the slashes, the rising slash, the jumping slash, the combination's, the thrust, the swing's
		 * rise and landing, the dive. */
		constexpr int32 SlashAttack = 0x5CE, SecondSlashAttack = 0x5CF, RisingSlashAttack = 0x5D0, JumpSlashAttack = 0x5D1;
		constexpr int32 ComboFirstAttack = 0x5D2, ComboSecondAttack = 0x5D3, ComboRiseAttack = 0x5D4;
		constexpr int32 ThrustAttack = 0x5D5, SwingAttack = 0x5D6, SwingLandingAttack = 0x5D7, DiveAttack = 0x5D8;
		constexpr int32 BashAttack = 0x5D9;
		/** The gravity its glides fall by (just under 0.007, as the program keeps it), its swings', and the event that
		 * starts a strike. */
		constexpr float GlideGravity = std::bit_cast<float>(0x3BE56041u), SwingGravity = 0.7f;
		constexpr uint32 StrikeEvent = 1u << 5;
		/** How steep its dive is against its way ahead, and over a stage flown through, where its pose is another this near
		 * the view's foot. */
		constexpr float Slant = 0.9f, SlantSquared = 0.80999994f, FlownSlant = 0.86f, FlownSlantSquared = 0.7396f;
		constexpr float NearFoot = 140.0f;
		constexpr int32 DiveLow = 0x59;
		constexpr float Epsilon = 1.1920929e-07f;
	}

	FValkyrie::FValkyrie(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FValkyrie::Request(uint16 Next)
	{
		// Made by a carrier, its first idle is its readying pose.
		if (Next == ObjectAction::Idle && bArming)
		{
			Next = ValkyrieAction::Arming;
			bArming = false;
		}
		FRefinedEnemy::Request(Next);
	}

	int32 FValkyrie::MapAnimation(int32 Request)
	{
		// The leader wears the next pose of most pairs.
		const int32 L = Leads() ? 1 : 0;
		const int32 Now = BodySprite.Animation;
		const int32 Fallen = (Seed & 1u) != 0 ? 0x6C : 0x72;
		switch (Request)
		{
		case 10000: return L << 2;
		case 10001: return 100 | L;
		case 10002: return 0x31 + L * 4;
		case 10003: return 0x30 + L * 4;
		case 10004: return 0x32 + L * 4;
		case 10005: return 0x33 + L * 4;
		case 10007: return 0x39 + L * 4;
		case 10008: return 0x38 + L * 4;
		case 10009: return 0x3A + L * 4;
		case 10010: return 0x3B + L * 4;
		case 10012: return 0x29 + L * 4;
		case 10013: return 0x28 + L * 4;
		case 10014: return 0x2A + L * 4;
		case 10015: return 0x2B + L * 4;
		case 10016: return 0x4B;
		case 10017: return 0x4C;
		case 10018:
		case 10019: return 0x4D;
		case 10020: return 0x4E | L;
		// Its falls: standing, its own; felled, one of two by the word its making drew.
		case 10021: return HitPoints != 0 ? 0x66 : Fallen;
		case 10022: return HitPoints != 0 ? 0x67 : Fallen + 1;
		case 10023: return HitPoints != 0 ? 0x68 : Fallen + 2;
		case 10028: return HitPoints != 0 ? 0x69 : Fallen + 3;
		case 10029:
			switch (Now)
			{
			case 0x69: return 0x6A | L;
			case 0x6F: return 0x70 | L;
			case 0x75: return 0x76 | L;
			case 0x6A:
			case 0x6B:
			case 0x70:
			case 0x71:
			case 0x76:
			case 0x77: return Now;
			default: return -1;
			}
		case 10030: return static_cast<int32>(Seed & 3u) | 0x80;
		case 10031: return 0x40 | L;
		case 10032: return 0x42;
		case 10033: return 0x45;
		case 10034: return 0x49 + L;
		case 10035: return 0x43;
		case 10038: return 0x44;
		case 10046: return 0xE;
		case 10047: return 0xF;
		case 10048: return 0x10 | L;
		case 10050: return 0x88;
		case 10051: return 0x89;
		case 10052: return 0x5E | L;
		case 10053:
		case 10056: return 0x61 + L;
		case 10054:
		case 10057: return 99;
		case 10055: return 0x60;
		case 10058: return 0x8A | L;
		case 10059: return 0x8C;
		case 10060: return 0x8D + L;
		case 10061: return 0x88;
		case 10062: return 6 | L;
		// Its glide: setting off from its rise, going on, slowing and turning back.
		case 20012: return Now == 0x4C ? 0x50 : (Now == 0x53 || Now == 0x56 ? 0x54 : 0x51);
		case 20013: return (Now | 4) == 0x55 ? 0x52 : 0x53;
		case 20014: return Now == 0x53 || Now == 0x56 ? 0x56 : 0x55;
		case 20015: return 0x57;
		case 20016: return 0x4F;
		case 20018: return 8 | L;
		case 20019: return 10;
		case 20020: return 0xB + L;
		case 20021:
		case 20024: return 0xD + L;
		case 20022: return 0xF;
		case 20023: return 0x10 | L;
		case 20025:
		case 20026: return 0x13;
		case 20027: return 0x24 | L;
		case 20028: return 0x26;
		case 20029: return 0x27;
		case 20030: return 0x21;
		case 20031: return 0x22;
		case 20032: return 0x23;
		case 20033: return 0x15 + L;
		case 20034: return 0x17;
		case 20035: return 0x18 | L;
		case 20036: return 0x1B + L;
		case 20037: return 0x1D;
		case 20038: return 0x1E;
		case 20039: return 0x1F + L;
		case 20040: return 0x46;
		case 20041: return 0x47;
		case 20042: return 0x48;
		default: return -1;
		}
	}

	std::array<float, 4> FValkyrie::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	int32 FValkyrie::IdleChoiceFrames(uint16 Ended) const
	{
		return Leads() ? Parameters.Int(Parameter::LeaderIdle) : FRefinedEnemy::IdleChoiceFrames(Ended);
	}

	FMoveSpeeds FValkyrie::WalkSpeeds() const
	{
		// Its own pace, the object's gain and slowing.
		return {Parameters.Float(Parameter::MoveSpeed), 0.4f, 0.2f};
	}

	FMoveSpeeds FValkyrie::RunSpeeds() const
	{
		return Leads()
			? FMoveSpeeds{Parameters.Float(Parameter::LeaderDashSpeed), Parameters.Float(Parameter::LeaderDashAcceleration),
				Parameters.Float(Parameter::LeaderDashDeceleration)}
			: FMoveSpeeds{Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashAcceleration),
				Parameters.Float(Parameter::DashDeceleration)};
	}

	std::array<float, 2> FValkyrie::DashSpeed() const
	{
		return {Parameters.Float(Parameter::AvoidSpeed), 0.0f};
	}

	std::array<float, 2> FValkyrie::DashSlowing() const
	{
		return {Parameters.Float(Parameter::AvoidDeceleration), 0.0f};
	}

	int32 FValkyrie::Choose(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Gap = Of.Gap, Rise = Of.Height;
		constexpr int32 Walk = ObjectAction::Walk, Guard = ObjectAction::Guard, Turn = ObjectAction::Turn;
		if (Of.bBehind)
		{
			if (Short <= Gap)
			{
				constexpr int32 Choices[] = {Turn, Walk};
				constexpr int32 Weights[] = {0xCCCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			return Turn;
		}
		if (Short <= Gap)
		{
			if (Long <= Gap)
			{
				constexpr int32 Choices[] = {Walk, ValkyrieAction::GlideAttack};
				constexpr int32 Weights[] = {0x9999, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xCCCC);
			}
			if (Middle <= Gap)
			{
				constexpr int32 Choices[] = {Walk, ValkyrieAction::GuardedMove};
				constexpr int32 Weights[] = {0xCCCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			constexpr int32 Choices[] = {Walk, Guard, ValkyrieAction::GuardedMove, ValkyrieAction::GlideAttack};
			constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
		}
		// Close: by how far above it its target stands.
		if (Parameters.Float(Parameter::FarHeight) <= Rise)
		{
			if (Parameters.Float(Parameter::LimitHeight) <= Rise)
			{
				constexpr int32 Choices[] = {-1, Guard, ValkyrieAction::GuardedMove, ValkyrieAction::GlideAttack};
				constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x1999, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
			}
			constexpr int32 Choices[] = {ValkyrieAction::RisingSlash, -1, Guard, ValkyrieAction::GuardedMove, Walk, ValkyrieAction::GlideAttack};
			constexpr int32 Weights[] = {0x3333, 0x3333, 0x4CCC, 0x1999, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
		}
		constexpr int32 Choices[] = {ValkyrieAction::SecondSlash, ValkyrieAction::Slash, Guard, ValkyrieAction::GuardedMove, Walk, ValkyrieAction::GlideAttack};
		constexpr int32 Weights[] = {0x3333, 0x4CCC, 0x3333, 0x1999, 0x1999, 0x1999};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
	}

	int32 FValkyrie::ChooseLeading(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Gap = Of.Gap, Rise = Of.Height;
		const bool bFar = Parameters.Float(Parameter::FarHeight) <= Rise;
		const bool bBeyond = Parameters.Float(Parameter::LimitHeight) <= Rise;
		constexpr int32 Walk = ObjectAction::Walk, Guard = ObjectAction::Guard, Turn = ObjectAction::Turn;
		constexpr int32 Dash = ObjectAction::Dash;
		if (Of.bBehind)
		{
			if (Gap < Nearest)
			{
				constexpr int32 Choices[] = {Turn, Dash};
				constexpr int32 Weights[] = {0x4CCC, 0xB332};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			if (Short <= Gap)
			{
				constexpr int32 Choices[] = {Turn, Walk};
				constexpr int32 Weights[] = {0x6666, 0x9999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			return Turn;
		}
		if (Gap < Nearest)
		{
			if (bFar && bBeyond)
			{
				constexpr int32 Choices[] = {Dash, Guard, ValkyrieAction::GlideAttack};
				constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			if (bFar)
			{
				constexpr int32 Choices[] = {ValkyrieAction::RisingSlash, Dash, Guard, ValkyrieAction::GlideAttack};
				constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x3333, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			constexpr int32 Choices[] = {ValkyrieAction::Combination, ValkyrieAction::Thrust, Dash, ValkyrieAction::Slash, ValkyrieAction::SecondSlash, ValkyrieAction::GuardedMove};
			constexpr int32 Weights[] = {0x4CCC, 0x3333, 0x3333, 0x1999, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
		}
		if (Gap < Short)
		{
			if (bFar && bBeyond)
			{
				constexpr int32 Choices[] = {Guard, Dash, ValkyrieAction::GlideAttack};
				constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			if (bFar)
			{
				constexpr int32 Choices[] = {ValkyrieAction::RisingSlash, Guard, Dash, ValkyrieAction::GlideAttack};
				constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x3333, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			constexpr int32 Choices[] = {ValkyrieAction::Thrust, ValkyrieAction::RollSwing, Guard, ValkyrieAction::Slash, ValkyrieAction::SecondSlash, Dash};
			constexpr int32 Weights[] = {0x4CCC, 0x3333, 0x3333, 0x1999, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
		}
		if (Long <= Gap)
		{
			constexpr int32 Choices[] = {Walk, ValkyrieAction::GlideAttack};
			constexpr int32 Weights[] = {0x9999, 0x6666};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (bFar && bBeyond)
		{
			constexpr int32 Choices[] = {ValkyrieAction::GuardedMove, Walk, ValkyrieAction::GlideAttack};
			constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x4CCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		if (Middle <= Gap)
		{
			if (bFar)
			{
				constexpr int32 Choices[] = {ValkyrieAction::LeapRollSwing, ValkyrieAction::GuardedMove, Walk, ValkyrieAction::GlideAttack};
				constexpr int32 Weights[] = {0x1999, 0x6666, 0x4CCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			constexpr int32 Choices[] = {ValkyrieAction::RollSwing, ValkyrieAction::GuardedMove, ValkyrieAction::GlideAttack};
			constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		if (bFar)
		{
			constexpr int32 Choices[] = {ValkyrieAction::JumpSlash, ValkyrieAction::LeapRollSwing, ValkyrieAction::GuardedMove, Walk, ValkyrieAction::GlideAttack};
			constexpr int32 Weights[] = {0x4CCC, 0x3333, 0x3333, 0x3333, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		constexpr int32 Choices[] = {ValkyrieAction::Thrust, ValkyrieAction::RollSwing, Guard, ValkyrieAction::GuardedMove, ValkyrieAction::GlideAttack};
		constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x3333, 0x1999, 0x1999};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
	}

	bool FValkyrie::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Leads() ? ChooseLeading(Measure) : Choose(Measure);
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Gap = Measure.Gap;
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// Within its short range it walks out to its middle; from short to middle it closes in; from middle to long
			// it walks to its short; beyond long it closes in.
			float Distance = Middle;
			if (Short < Gap)
			{
				Distance = Middle < Gap && Gap <= Long ? Short : 0.0f;
			}
			return OrderWalk(Distance, *Target, false);
		}
		case ValkyrieAction::GuardedMove:
		{
			// It faces its target and moves on its guard to a distance short of it by how near it stands.
			FacingX = Measure.Side;
			float Distance = Short;
			if (Nearest < Gap)
			{
				Distance = Middle;
				if (Short < Gap)
				{
					Distance = Short;
					if (Middle < Gap)
					{
						Distance = Gap <= Long ? Middle : Long;
					}
				}
			}
			Point = {Measure.Place[0] - Distance * Measure.Side, Measure.Place[1]};
			break;
		}
		case ValkyrieAction::GlideAttack:
		{
			// Facing its target, it glides past it on its own height: further on by its middle to long ranges when near,
			// else the offset either way.
			if (Measure.bBehind)
			{
				FacingX = -FacingX;
			}
			Point = {Body.Motion.Position[0] + Gap * Measure.Side, Body.Motion.Position[1]};
			float Offset = Parameters.Float(Parameter::GlideOffset);
			if (Gap <= Offset)
			{
				Offset = Combat::RandomBetween(Random, Middle, Long) * Measure.Side;
			}
			else if ((Random.Next() & 1u) != 0)
			{
				Offset = -Offset;
			}
			Point[0] = Offset + Point[0];
			break;
		}
		case ValkyrieAction::JumpSlash:
		case ValkyrieAction::LeapRollSwing:
			Point = {Measure.Place[0], Measure.Place[1] + 50.0f};
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FValkyrie::ClassAction(uint16 Number)
	{
		bool bDone = false;
		switch (Number)
		{
		case ValkyrieAction::GuardedMove:
			// It moves on its guard, then holds it.
			if (GuardedMoveTo({1.0f, 1.0f, 1.0f}, 1, Point))
			{
				Request(ObjectAction::Guard);
			}
			return;
		case ValkyrieAction::GlideAttack:
			bDone = GlideAttack();
			break;
		case ValkyrieAction::Slash:
			AttackId = SlashAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::SlashSpeed),
				Parameters.Float(Parameter::SlashDeceleration), 1, 20018, 20019, 20020, -1, -1, false);
			break;
		case ValkyrieAction::SecondSlash:
			AttackId = SecondSlashAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::SlashSpeed),
				Parameters.Float(Parameter::SlashDeceleration), 1, 20021, 20022, 20023, -1, -1, false);
			break;
		case ValkyrieAction::RisingSlash:
			AttackId = RisingSlashAttack;
			RisingSlash(1);
			return;
		case ValkyrieAction::JumpSlash:
			bDone = JumpSlash();
			break;
		case ValkyrieAction::Combination:
			bCutting = true;
			bDone = Combination(1);
			break;
		case ValkyrieAction::Thrust:
			AttackId = ThrustAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::ThrustSpeed),
				Parameters.Float(Parameter::ThrustDeceleration), 1, 20033, 20034, 20035, -1, -1, false);
			break;
		case ValkyrieAction::RollSwing:
			bDone = Swing(1);
			break;
		case ValkyrieAction::LeapRollSwing:
			bDone = LeapRollSwing();
			break;
		case ValkyrieAction::Arming:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x91);
			}
			bDone = AnimationEnded();
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FValkyrie::GlideAttack()
	{
		constexpr uint32 Level = 1;
		// Its point follows its target while it may be targeted.
		const bool bTargeted = Target != nullptr && Target->CanBeTargeted();
		if (bTargeted)
		{
			Point = Target->Body.Motion.Position;
		}
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (!Glide(Point[0], 15.0f, 0.3f, 0.3f, 0.5f, Level + 1, {FacingX * 10.0f, -20.0f}))
			{
				return false;
			}
			// Over a target ahead, not above it and within its middle range across and down: the dive; else it lands.
			uint16 Next = 2;
			if (bTargeted)
			{
				const FTargetMeasure Measure = MeasureTarget(*Target);
				const float Middle = Ranges()[2];
				if (!Measure.bBehind && 0.0f <= Measure.Below && Measure.Gap <= Middle && Measure.Height <= Middle)
				{
					Next = 1;
				}
			}
			Sequence.SetStep(Level, Next);
			return false;
		}
		case 1:
			return Dive(Parameters.Float(Parameter::GlideRise), 1.0f, Level + 1);
		case 2:
			return FallToLanding(Level + 1, MapAnimation(20015), MapAnimation(20016));
		default:
			return false;
		}
	}

	bool FValkyrie::Glide(float PlaceX, float Top, float Gain, float Slowing, float StopAt, uint32 Level,
		std::array<float, 2> SetOff)
	{
		ObjectFlags[0] |= Object::NoPush | Object::OwnMotion;
		const uint16 Step = Sequence.Steps()[Level];
		switch (Step)
		{
		case 0:
			if (PlayToEnd(Level + 1, 10016))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Its rise, sent off, until it falls or lands.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10017);
				VelocityX = SetOff[0];
				Body.Ground.VerticalVelocity = SetOff[1];
				return false;
			}
			if (Body.Ground.VerticalVelocity <= 0.0f && !Grounded())
			{
				return false;
			}
			Body.Ground.VerticalVelocity = 0.0f;
			Sequence.SetStep(Level, 2);
			return false;
		case 2:
		case 3:
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(20012);
			}
			if (AnimationEnded())
			{
				ChangeAnimation(20012);
			}
			Gravity = GlideGravity;
			// Gaining speed across to its top.
			VelocityX = VelocityX < 0.0f ? -std::min(Top, Gain - VelocityX) : std::min(Top, VelocityX + Gain);
			const auto& Own = Body.Motion.Position;
			const float Across = StagePlaces::Distance(Own, {NearerX(Own[0], PlaceX), 0.0f},
				StagePlaces::EMeasure::Across);
			const auto Bounds = Ranges();
			const uint32 Age = Sequence.Ages()[Level];
			// Past the place by its short range, it turns back (or, on its way back, slows).
			if (20u < Age && Bounds[1] <= Across && !LiesAhead(PlaceX))
			{
				Sequence.SetStep(Level, Step == 2 ? 5 : 4);
				return false;
			}
			// Near enough to it, it slows (setting off, only after a while).
			if ((Step == 2 ? 40u : 0u) < Age && Bounds[0] <= Across && Across <= Bounds[2])
			{
				Sequence.SetStep(Level, 4);
				return false;
			}
			break;
		}
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20013);
			}
			if (AnimationEnded())
			{
				ChangeAnimation(20013);
			}
			Gravity = GlideGravity;
			VelocityX = Ease(VelocityX, Slowing, StopAt);
			if (std::fabs(VelocityX) <= StopAt)
			{
				return true;
			}
			break;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				FacingX = -FacingX;
				SetAnimation(20014);
			}
			if (AnimationEnded())
			{
				ChangeAnimation(20014);
			}
			Gravity = GlideGravity;
			VelocityX = Ease(VelocityX, Slowing, 0.0f);
			if (std::fabs(VelocityX) <= 0.0f)
			{
				// Stopped, it sets off again the way it now faces.
				VelocityX = FacingX * 0.1f;
				Sequence.SetStep(Level, 3);
			}
			break;
		default:
			break;
		}
		return Grounded();
	}

	bool FValkyrie::Dive(float Rise, float Rate, uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush | Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Back and up, slowing, until its pose starts the strike.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x58);
				const float Back = -FacingX;
				const float Length = std::sqrt(FacingX * FacingX + 0.48999998f);
				if (Epsilon <= Length)
				{
					const float Share = Rise / Length;
					VelocityX = Share * Back;
					Body.Ground.VerticalVelocity = Share * -0.7f;
				}
				else
				{
					VelocityX = 0.0f;
					Body.Ground.VerticalVelocity = 0.0f;
				}
			}
			Gravity = 0.0f;
			{
				const float Slowing = Parameters.Float(Parameter::GlideRiseSlowing);
				VelocityX = Ease(VelocityX, Slowing, 0.0f);
				Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Slowing, 0.0f);
			}
			AnimationRate = Rate;
			if ((BodyEvents.Flags & StrikeEvent) != 0)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			// Down and ahead, striking, until it lands; over a stage flown through at a pace and a slant of its own,
			// its pose changed as it nears the view's foot.
			const bool bFlown = Objects != nullptr && Objects->Flown();
			if (Sequence.OnEntry(Level, true))
			{
				const float Length = std::sqrt(FacingX * FacingX + (bFlown ? FlownSlantSquared : SlantSquared));
				if (Epsilon <= Length)
				{
					const float Share = Parameters.Float(bFlown ? Parameter::FlownGlideFall : Parameter::GlideFall) / Length;
					VelocityX = FacingX * Share;
					Body.Ground.VerticalVelocity = Share * (bFlown ? FlownSlant : Slant);
				}
				else
				{
					VelocityX = 0.0f;
					Body.Ground.VerticalVelocity = 0.0f;
				}
			}
			if (bFlown && Objects->Camera().Bottom() - NearFoot < Body.Motion.Position[1])
			{
				ChangeAnimation(DiveLow);
			}
			Gravity = 0.0f;
			AttackId = DiveAttack;
			if (Grounded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x5A + (Leads() ? 1 : 0));
			}
			if (!AnimationEnded())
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

	void FValkyrie::RisingSlash(uint32 Level)
	{
		const auto WindUp = [this, Level](int32 Pose)
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Pose);
			}
			if (BodySprite.MainTrackTurnedBack() || (BodyEvents.Flags & StrikeEvent) != 0)
			{
				Sequence.SetStep(Level, static_cast<uint16>(Sequence.Steps()[Level] + 1));
			}
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			WindUp(20027);
			return;
		case 1:
			if (static_cast<int64>(Parameters.Float(Parameter::AirSlashStart)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return;
		case 2:
			WindUp(20028);
			return;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::AirSlashSpeedX) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::AirSlashSpeedY);
			}
			ObjectFlags[0] |= Object::OwnMotion;
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 4);
			}
			return;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20029);
			}
			ObjectFlags[0] |= Object::OwnMotion;
			if (AnimationEnded() || Grounded())
			{
				Request(ObjectAction::Fall);
			}
			return;
		default:
			return;
		}
	}

	bool FValkyrie::JumpSlash()
	{
		AttackId = JumpSlashAttack;
		const std::array<float, 2> Leap = LeapSpeedTo(Parameters.Float(Parameter::JumpSlashPace), 0.7f,
			Body.Motion.Position, Point);
		return JumpAttack(Parameters.Float(Parameter::JumpSlashRise), 1, MapAnimation(10016), MapAnimation(10017),
			20030, 20031, 20032, MapAnimation(10019), MapAnimation(10020), Leap, false);
	}

	bool FValkyrie::Combination(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			AttackId = ComboFirstAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::SlashSpeed), Parameters.Float(Parameter::SlashDeceleration),
				Level + 1, 20018, 20019, -1, -1, -1, false))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (!Leads())
			{
				AttackId = ComboSecondAttack;
				return AttackSequence(1.0f, Parameters.Float(Parameter::SlashSpeed),
					Parameters.Float(Parameter::SlashDeceleration), Level + 1, -1, 20022, 20023, -1, -1, false);
			}
			// The leader rises slashing, then dives.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20025);
				VelocityX = Parameters.Float(Parameter::RiseUpSpeedX) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::RiseUpSpeedY);
			}
			ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
			AttackId = ComboRiseAttack;
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			return Leads() && Dive(Parameters.Float(Parameter::ComboDiveRise), Parameters.Float(Parameter::ComboDiveRate),
				Level + 1);
		default:
			return false;
		}
	}

	bool FValkyrie::Swing(uint32 Level)
	{
		const std::array<float, 2> Speed{Parameters.Float(Parameter::SwingSpeedX) * FacingX,
			-Parameters.Float(Parameter::SwingSpeedY)};
		return RollSwing(SwingGravity, Level, Grounded() ? 20036 : 20037, 20038, 20038, 20039, Speed, SwingAttack,
			SwingAttack, SwingLandingAttack, false);
	}

	bool FValkyrie::LeapRollSwing()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 10016))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				const std::array<float, 2> Leap = LeapSpeedTo(Parameters.Float(Parameter::SwingLeapPace), 0.7f,
					Body.Motion.Position, Point);
				VelocityX = Leap[0];
				Body.Ground.VerticalVelocity = Leap[1];
				SetAnimation(10017);
			}
			ObjectFlags[0] |= Object::OwnMotion;
			if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			return Swing(Level + 1);
		default:
			return false;
		}
	}

	bool FValkyrie::CounterStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			int32 Next = 2;
			const float Nearest = Ranges()[0];
			if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0])
				&& DistanceAcross(*Engaged, true) < Nearest && DistanceDown(*Engaged, true) < Nearest)
			{
				constexpr int32 Choices[] = {3, 1};
				constexpr int32 Weights[] = {0x9999, 0x6666};
				constexpr int32 LeaderWeights[] = {0xB332, 0x4CCC};
				Next = Leads() ? Combat::WeightedPick(Random, Choices, LeaderWeights, 0xFFFE)
					: Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			Sequence.SetStep(Level, static_cast<uint16>(Next));
			return false;
		}
		case 1:
			return ShieldBash(Level + 1);
		case 2:
			if (Leads())
			{
				return Swing(Level + 1);
			}
			AttackId = ThrustAttack;
			return AttackSequence(1.0f, Parameters.Float(Parameter::ThrustSpeed),
				Parameters.Float(Parameter::ThrustDeceleration), Level + 1, 20033, 20034, 20035, -1, -1, false);
		case 3:
			return Combination(Level + 1);
		default:
			return false;
		}
	}

	bool FValkyrie::ShieldBash(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			AttackId = BashAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::BashSpeed), Parameters.Float(Parameter::BashDeceleration),
				Level + 1, 20040, 20041, 20042, Parameters.Int(Parameter::BashWindUp), -1, false))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			return PlayToEnd(Level + 1, 10034);
		default:
			return false;
		}
	}
}
