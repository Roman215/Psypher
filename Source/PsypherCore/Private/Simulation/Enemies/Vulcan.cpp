#include "Simulation/Enemies/Vulcan.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/Salamander.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Shots/RefinedShot.h"

#include <bit>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0x1013;
			constexpr std::size_t MoveSpeed = 0x1014, MoveGain = 0x1015, MoveSlowing = 0x1016;
			constexpr std::size_t DashSpeed = 0x1017, DashGain = 0x1018, DashSlowing = 0x1019, DashFrom = 0x101A;
			constexpr std::size_t BackstepSpeed = 0x101B;
			constexpr std::size_t SlashSpeed = 0x101F, SlashDownSpeed = 0x1020;
			constexpr std::size_t ThrustRise = 0x1021, ThrustSpeed = 0x1022, ThrustSlowing = 0x1023;
			constexpr std::size_t LandFallWait = 0x1024, LandLandWait = 0x1025, LandRise = 0x1026, LandRiseSlowing = 0x1027,
				LandFallSpeed = 0x1028, LandPillarHalf = 0x1029, LandPillarInterval = 0x102A, LandPillarApart = 0x102B,
				LandPillarStep = 0x102C;
			constexpr std::size_t TackleSpeed = 0x102D, TackleSlowing = 0x102E, TackleCharge = 0x102F;
			constexpr std::size_t BoltCount = 0x1030, BoltInterval = 0x1031, BoltApart = 0x1032, BoltApartArched = 0x1033;
			constexpr std::size_t FriendCount = 0x1034, FriendApart = 0x1035;
			constexpr std::size_t PillarWait = 0x1036, PillarFrames = 0x1037, PillarInterval = 0x1038;
			constexpr std::size_t RangeNearest = 0x1039, RangeShort = 0x103A, RangeMiddle = 0x103B, RangeLong = 0x103C;
		}

		/** Its hand: the box its bolts and its landing's pillars leave from. */
		constexpr uint32 HandBox = 3;
		/** The gravity its arched bolts fall by. */
		const float BoltPull = std::bit_cast<float>(0x3F333333u);
		/** Its attacks: the slash, the slash down, the landing thrust's fall and its landing, the thrust and the tackle. */
		constexpr int32 SlashAttack = 0x6F4, SlashDownAttack = 0x6F5, FallAttack = 0x6F8, LandedAttack = 0x6F9,
			ThrustAttack = 0x6FA;
		/** Its tables' heights: a target this far above or below it is high, this far very high. */
		constexpr float High = 150.0f, VeryHigh = 400.0f;
	}

	FVulcan::FVulcan(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: the enemy's height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FVulcan::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return 3;
		case 10001: return 0x47;
		case 10002:
		case 10012: return 9;
		case 10003:
		case 10013: return 8;
		case 10004:
		case 10014: return 10;
		case 10005:
		case 10015: return 0xB;
		case 10007: return 0x11;
		case 10008: return 0x10;
		case 10009: return 0x12;
		case 10010: return 0x13;
		case 10021: return 0x48;
		case 10022: return 0x49;
		case 10027: return HasEffect(EffectKind::Stun) ? 0x51 : 0x4A;
		case 10030: return 0x4B;
		case 10031: return 0x14;
		case 10032: return 0x15;
		case 10033: return 0x16;
		case 10034: return 0x17;
		case 10042:
		case 10043:
		case 10044:
		case 10045: return MapAnimation(Request - 11);
		case 10046: return 0x28;
		case 10047: return 0x29;
		case 10048: return 0x2A;
		case 10058: return (BodySprite.Animation == MapAnimation(10022) ? 1 : 0) | 0x50;
		case 10059: return 0x53;
		case 10060: return 0x54;
		case 10062: return 7;
		case 10063: return 2;
		case 20006: return 0x43;
		case 20007:
		case 20008: return 0x44;
		case 20009: return 0x45;
		default: return -1;
		}
	}

	void FVulcan::DressShot(int32 Kind, FShotLook& Look)
	{
		switch (Kind)
		{
		case VulcanShot::LandingFlame:
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x2B;
			return;
		case VulcanShot::Pillar:
		case VulcanShot::Pillars:
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x57;
			return;
		case VulcanShot::Bolt:
		case VulcanShot::ArchedBolt:
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x56;
			return;
		default:
			return;
		}
	}

	std::array<float, 4> FVulcan::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FVulcan::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	FMoveSpeeds FVulcan::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashGain),
			Parameters.Float(Parameter::DashSlowing)};
	}

	float FVulcan::RunFrom() const
	{
		return Parameters.Float(Parameter::DashFrom);
	}

	std::array<float, 2> FVulcan::HopBackSpeed() const
	{
		return {Parameters.Float(Parameter::BackstepSpeed), 0.0f};
	}

	int32 FVulcan::IdleChoiceFrames(uint16) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleFrames));
	}

	bool FVulcan::Hovers() const
	{
		const uint16 Number = Action();
		if (VulcanAction::Slash <= Number && Number <= VulcanAction::Combination)
		{
			return false;
		}
		return FRefinedEnemy::Hovers();
	}

	bool FVulcan::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		// Worn and alone (no other body on its side about), it calls its salamanders.
		if (HitPointShare() < 0.5f && Objects != nullptr)
		{
			FActorQuery Friends;
			Friends.Source = this;
			Friends.Side = EQuerySide::Friendly;
			Friends.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
				| FActorQuery::Attached | FActorQuery::Status3;
			if (Objects->Query(Friends) == nullptr)
			{
				Request(VulcanAction::CallFriends);
				return true;
			}
		}
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		const int32 Chosen = Choose(Of);
		const auto Bounds = Ranges();
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// To its short range from within its nearest, to its middle from within its short, else up to it.
			float Distance = Bounds[1];
			if (Bounds[0] < Of.Gap)
			{
				Distance = Bounds[1] < Of.Gap ? 0.0f : Bounds[2];
			}
			return OrderWalk(Distance, *Engaged, false);
		}
		case VulcanAction::Tackle:
			// Turned to it, its point past it by its short range at its own height.
			FacingX = Of.Side;
			Point = {StagePlaces::WrapX(StageLayout(), Body.Motion.Position[0] + (Bounds[1] + Of.Gap) * Of.Side),
				Body.Motion.Position[1]};
			break;
		case VulcanAction::FireBolts:
			Point = Of.Place;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FVulcan::Choose(const FTargetMeasure& Of)
	{
		using namespace VulcanAction;
		constexpr int32 Walk = ObjectAction::Walk, Turn = ObjectAction::Turn, HopBack = EnemyAction::HopBack;
		const auto Bounds = Ranges();
		if (Of.bBehind)
		{
			if (Bounds[1] <= Of.Gap)
			{
				const int32 Choices[] = {Turn, Walk};
				const int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			const int32 Choices[] = {Turn, Walk, LandingThrust};
			const int32 Weights[] = {0x9999, 0x4CCC, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		if (Bounds[1] <= Of.Gap)
		{
			if (Bounds[2] <= Of.Gap)
			{
				const int32 Choices[] = {Walk, Tackle, FirePillars};
				const int32 Weights[] = {0x9999, 0x3333, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			if (High <= Of.Height)
			{
				if (VeryHigh <= Of.Height)
				{
					const int32 Choices[] = {Tackle, Walk, FirePillars};
					const int32 Weights[] = {0x4CCC, 0x6666, 0x4CCC};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
				}
				// Above it, or level with or below it.
				if (Of.Below <= 0.0f)
				{
					const int32 Choices[] = {FireBolts, Tackle, Walk};
					const int32 Weights[] = {0x7FFF, 0x3333, 0x4CCC};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
				}
				const int32 Choices[] = {FireBolts, LandingThrust, Walk, FirePillars};
				const int32 Weights[] = {0x7FFF, 0x1999, 0x4CCC, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
			}
			const int32 Choices[] = {FireBolts, Tackle, LandingThrust, Walk, FirePillars};
			const int32 Weights[] = {0x6666, 0x4CCC, 0x4CCC, 0x4CCC, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0x16663);
		}
		if (High <= Of.Height)
		{
			const int32 Choices[] = {Thrust, LandingThrust, Walk};
			const int32 Weights[] = {0x3333, 0x4CCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xB332);
		}
		const int32 Choices[] = {Slash, SlashDown, Thrust, HopBack, Combination, Walk};
		const int32 Weights[] = {0x3333, 0x3333, 0x3333, 0x3333, 0x1999, 0x3333};
		return Combat::WeightedPick(Random, Choices, Weights, 0x11998);
	}

	void FVulcan::ClassAction(uint16 Number)
	{
		using namespace VulcanAction;
		switch (Number)
		{
		case Slash:
			AttackId = SlashAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::SlashSpeed), 0.5f, 1, 0x31, 0x33, 0x34, -1, -1, false))
			{
				EndAction(0);
			}
			return;
		case SlashDown:
			AttackId = SlashDownAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::SlashDownSpeed), 0.5f, 1, 0x36, 0x37, 0x38, -1, -1,
				false))
			{
				EndAction(0);
			}
			return;
		case Thrust:
			AttackId = ThrustAttack;
			if (ThrustSteps(1.0f, 1, 0x2D))
			{
				EndAction(0);
			}
			return;
		case LandingThrust:
			LandingThrustStep();
			return;
		case Tackle:
			TackleStep();
			return;
		case Combination:
			if (CombinationSteps(1))
			{
				EndAction(0);
			}
			return;
		case FireBolts:
			FireBoltsStep();
			return;
		case CallFriends:
			CallFriendsStep();
			return;
		case FirePillars:
			FirePillarsStep();
			return;
		default:
			return;
		}
	}

	bool FVulcan::RiseSteps(float Rate, uint32 Level, uint32 Frames)
	{
		ObjectFlags[0] |= Object::NoPush;
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(0x39);
			RisePoint = Body.Motion.Position;
			// At its target's height when that stands ahead within its middle range.
			if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0])
				&& DistanceAcrossTo(Engaged->Body.Motion.Position[0]) < Parameters.Float(Parameter::RangeMiddle))
			{
				RisePoint[1] = Engaged->Body.Motion.Position[1];
			}
		}
		AnimationRate = Rate;
		if (Sequence.Ages()[Level] <= Frames)
		{
			const float Rise = Parameters.Float(Parameter::ThrustRise) * Rate;
			SteerToward(RisePoint, {Rise, Rise, 0.2f}, true, AnimationEnded());
			return false;
		}
		Point[1] = Body.Motion.Position[1];
		SetVelocity({0.0f, 0.0f});
		return true;
	}

	bool FVulcan::ThrustSteps(float Rate, uint32 Level, uint32 Frames)
	{
		ObjectFlags[0] |= Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (RiseSteps(Rate, Level, Frames))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			return AttackSequence(Rate, Parameters.Float(Parameter::ThrustSpeed), Parameters.Float(Parameter::ThrustSlowing),
				Level + 1, -1, 0x3A, 0x3B, -1, -1, false);
		default:
			return false;
		}
	}

	bool FVulcan::CombinationSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			AttackId = SlashAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::SlashSpeed), 0.5f, Level + 1, 0x31, 0x33, -1, -1, -1,
				false))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			AttackId = SlashDownAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::SlashDownSpeed), 0.5f, Level + 1, -1, 0x37, -1, -1, -1,
				false))
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			AttackId = ThrustAttack;
			return ThrustSteps(1.0f, Level + 1, 0x2D);
		default:
			return false;
		}
	}

	bool FVulcan::LandingThrustSteps(uint32 Level, uint32 LandFrames, uint32 FallFrames)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Up, slowing.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x2C);
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::LandRise);
			}
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Parameters.Float(Parameter::LandRiseSlowing));
			ObjectFlags[0] |= Object::NoPush;
			if (FallFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Down at speed, striking, until it lands.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x2D);
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::LandFallSpeed);
			}
			ObjectFlags[0] |= Object::NoPush;
			AttackId = FallAttack;
			if (Grounded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x2E);
				SetVelocity({0.0f, 0.0f});
			}
			ObjectFlags[1] |= Object1::Weightless;
			AttackId = LandedAttack;
			if (LandFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x2F);
			}
			ObjectFlags[1] |= Object1::Weightless;
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FVulcan::LandingThrustStep()
	{
		if (LandingThrustSteps(1, static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::LandLandWait))),
			static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::LandFallWait)))))
		{
			EndAction(0);
		}
		// Where it strikes, a flame, and rows of pillars either way.
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0);
		if (!Hand)
		{
			return;
		}
		LaunchGroundShot(VulcanShot::LandingFlame, *Hand, {FacingX, 0.0f}, 0, 1.0f, 100000.0f, 320.0f);
		const int32 Count = static_cast<int32>(Parameters.Float(Parameter::LandPillarHalf));
		const int32 Interval = static_cast<int32>(Parameters.Float(Parameter::LandPillarInterval));
		const float Apart = Parameters.Float(Parameter::LandPillarApart);
		const float Step = Parameters.Float(Parameter::LandPillarStep);
		LaunchGroundRow(VulcanShot::Pillars, *Hand, Apart, Step, 1.0f, 0.0f, Count, 0, Interval, 1);
		LaunchGroundRow(VulcanShot::Pillars, *Hand, -Apart, Step, 1.0f, 0.0f, Count, 0, Interval, 1);
	}

	void FVulcan::TackleStep()
	{
		ObjectFlags[0] |= Object::NoPush;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (RiseSteps(std::bit_cast<float>(0x3F333333u), 1,
				static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::TackleCharge)))))
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
			if (Charge(Parameters.Float(Parameter::TackleSpeed), 0.0f, 0.0f, Parameters.Float(Parameter::TackleSlowing),
				std::bit_cast<float>(0x3F333333u), 2, -1, 0x1A, 0x1B, Point, -1, ThrustAttack, -1, false, false))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FVulcan::FireBoltsStep()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (PlayToEnd(2, 0x20))
			{
				// At its target's place when that stands ahead within its short to long ranges; then high or low.
				Engaged = ThinkTarget();
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					const float Across = DistanceAcrossTo(Engaged->Body.Motion.Position[0]);
					const auto Bounds = Ranges();
					if (LiesAhead(Engaged->Body.Motion.Position[0]) && (Bounds[3] <= Bounds[1]
						? (Across <= Bounds[1] && Bounds[3] <= Across) : (Bounds[1] <= Across && Across <= Bounds[3])))
					{
						Point = Engaged->Body.Motion.Position;
					}
				}
				Sequence.SetStep(1, Point[1] <= DamageCentre()[1] ? 1 : 2);
			}
			break;
		case 1:
		case 2:
		{
			const bool bHigh = Sequence.Steps()[1] == 1;
			if (AttackSequence(1.0f, 0.0f, 0.5f, 2, -1, bHigh ? 0x21 : 0x23, bHigh ? 0x22 : 0x24, -1, -1, false))
			{
				EndAction(0);
			}
			break;
		}
		default:
			break;
		}
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0);
		if (!Hand)
		{
			return;
		}
		const int32 Count = static_cast<int32>(Parameters.Float(Parameter::BoltCount));
		const int32 Interval = static_cast<int32>(Parameters.Float(Parameter::BoltInterval));
		if (Sequence.Steps()[1] == 1)
		{
			// Arched onto its point, each the next one further along its way.
			const float Apart = Parameters.Float(Parameter::BoltApartArched);
			std::array<float, 2> At = Point;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const FShotRecord* Record = FindShot(VulcanShot::ArchedBolt);
				const float Pace = Record != nullptr ? Record->Speed() : 10.0f;
				const std::array<float, 2> Way = LeapSpeedTo(Pace, BoltPull, *Hand, At);
				if (FRefinedShot* Bolt = LaunchShot(VulcanShot::ArchedBolt, *Hand, Way, Index * Interval))
				{
					const float Speed = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
					Bolt->SetSpeeds(Speed, 0.0f, Speed);
				}
				At[0] = Apart * FacingX + At[0];
			}
			return;
		}
		// Straight at its point, each aimed the next one further along its way.
		const float Apart = Parameters.Float(Parameter::BoltApart);
		float AtX = Point[0];
		for (int32 Index = 0; Index < Count; ++Index)
		{
			LaunchShot(VulcanShot::Bolt, *Hand, {AtX - (*Hand)[0], Point[1] - (*Hand)[1]}, Index * Interval);
			AtX = Apart * FacingX + AtX;
		}
	}

	void FVulcan::CallFriendsStep()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			ObjectFlags[1] |= Object1::Weightless;
			if (PlayToEnd(2, 0x3F))
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x40);
			}
			ObjectFlags[1] |= Object1::Weightless;
			if ((BodyEvents.Flags & 32u) != 0)
			{
				Sequence.SetStep(1, 2);
			}
			return;
		case 2:
			if (Sequence.OnEntry(1, true) && Objects != nullptr)
			{
				// Salamanders in a row about it on the floors below, each coming in by its entry pose.
				const int32 Count = static_cast<int32>(Parameters.Float(Parameter::FriendCount));
				const float Apart = Parameters.Float(Parameter::FriendApart);
				for (int32 Index = 0; Index < Count; ++Index)
				{
					const float X = Body.Motion.Position[0] + (static_cast<float>(Index) * Apart * FacingX
						- FacingX * static_cast<float>(Count) * Apart * 0.5f);
					const float Floor = FloorHeightAt({X, Body.Motion.Position[1]});
					if (Floor < 100000.0f)
					{
						if (FRefinedEnemy* Friend = Objects->Summon(FSalamander::Type, 0, *this, {X, Floor}, FacingX))
						{
							Friend->EnterFromViewEdge(FacingX, 1);
						}
					}
				}
			}
			ObjectFlags[1] |= Object1::Weightless;
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(1, 3);
			}
			return;
		case 3:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x41);
			}
			if (240u < Sequence.Ages()[1] || (Body.Motion.ContactFlags & (1u << 6)) != 0)
			{
				Sequence.SetStep(1, 4);
			}
			return;
		case 4:
			if (PlayToEnd(2, 0x42))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FVulcan::CastSteps(uint32 Level, bool bDone, uint32 Frames, bool& bReady)
	{
		ObjectFlags[0] |= Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(4);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(5);
			}
			if (Frames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (!bDone)
			{
				bReady = true;
				return false;
			}
			Sequence.SetStep(Level, 3);
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(6);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FVulcan::FirePillarsStep()
	{
		// Over once its time is out or its target can no longer be targeted.
		const bool bDone = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::PillarFrames)))
			< Sequence.Ages()[0] || Engaged == nullptr || !Engaged->CanBeTargeted();
		bool bReady = false;
		if (CastSteps(2, bDone, static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::PillarWait))), bReady))
		{
			EndAction(0);
		}
		// While it casts, a pillar under its target every so often.
		if (bReady && Engaged != nullptr && Engaged->CanBeTargeted()
			&& Sequence.Ages()[2] % static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::PillarInterval))) == 0)
		{
			LaunchGroundShot(VulcanShot::Pillar, Engaged->Body.Motion.Position, {FacingX, 0.0f}, 0, 1.0f, 100000.0f,
				320.0f);
		}
	}

	bool FVulcan::DeathSequence(uint32 Level)
	{
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[0] &= ~Object::Floating;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			ObjectFlags[0] |= Object::TwentyFour;
			if (PlayToEnd(Level + 1, 0x4B))
			{
				SetVelocity({0.0f, 0.0f});
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			ObjectFlags[1] |= Object1::Pinned;
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x4C);
			}
			if (Grounded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			ObjectFlags[1] |= Object1::Pinned;
			return PlayToEnd(Level + 1, 0x4D);
		default:
			return false;
		}
	}
}
