#include "Simulation/Enemies/Troll.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** TROLL.*: its idle, its paces, its hop back, its upward strike's and stamp's speeds, its dive's wait, its
		 * ranges and heights. */
		namespace Parameter
		{
			constexpr std::size_t IdleTime = 0xEB8, MoveSpeed = 0xEB9, DashSpeed = 0xEBA;
			constexpr std::size_t BackstepSpeedX = 0xEBB, BackstepSpeedY = 0xEBC;
			constexpr std::size_t UpperSpeed = 0xEBD, StampSpeed = 0xEBE, DiveWait = 0xEBF;
			constexpr std::size_t RangeNearest = 0xEC5, RangeShort = 0xEC6, RangeMiddle = 0xEC7, RangeLong = 0xEC8;
			constexpr std::size_t FarHeight = 0xEC9, LimitHeight = 0xECA;
		}

		/** Its attacks: the punch, the upward strike, the stamp. */
		constexpr int32 PunchAttack = 0x5B2, UpperAttack = 0x5B3, StampAttack = 0x5B4;
		/** The gravity its leap and its thrown snowball fly under. */
		constexpr float Pull = 0.7f;
		/** The box its hand carries, where its snowballs leave from. */
		constexpr uint32 HandBox = 3;

		/** Its animations by request (-1: none); its walk's and its step back's stops are chosen apart. */
		constexpr int32 Poses[][2] = {
			{10000, 1}, {10001, 0x2C}, {10002, 7}, {10003, 6}, {10004, 8}, {10007, 0xF}, {10008, 0xE}, {10009, 0x10},
			{10012, 0x17}, {10013, 0x16}, {10014, 0x18}, {10015, 0x19}, {10016, 0x1B}, {10017, 0x1C}, {10018, 0x1D},
			{10019, 0x20}, {10020, 0x1E}, {10021, 0x2D}, {10022, 0x2E}, {10023, 0x2F}, {10028, 0x30}, {10029, 0x32},
			{10030, 0x31}, {10031, 0x26}, {10032, 0x27}, {10033, 0x28}, {10034, 0x29}, {10046, 0x49}, {10047, 0x4A},
			{10048, 0x4B}, {10050, 0x2A}, {10051, 0x2B}, {10058, 0x33}, {10059, 0x34}, {10060, 0x35}, {10061, 0x2A},
			{10062, 4}, {10063, 0x36}, {20006, 0x22}, {20007, 0x23}, {20008, 0x23}, {20009, 0x24},
		};
	}

	FTroll::FTroll(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FTroll::MapAnimation(int32 Request)
	{
		constexpr int32 WalkStop = 10005, BackStop = 10010;
		if (Request == WalkStop)
		{
			return StopPose(MapAnimation(10004), 9, 0xB, 18);
		}
		if (Request == BackStop)
		{
			return StopPose(MapAnimation(10009), 0x11, 0x13, 24);
		}
		for (const auto& [Number, Animation] : Poses)
		{
			if (Number == Request)
			{
				return Animation;
			}
		}
		return -1;
	}

	int32 FTroll::StopPose(int32 Moving, int32 Stop, int32 OtherStop, int32 FirstTime) const
	{
		// Stopping again keeps the stop it has; from its stride, the stop of the foot its stride's time stands on.
		const int32 Current = BodySprite.Animation;
		if (Current == Moving)
		{
			const uint32 Into = static_cast<uint32>(Simulation::TruncateToInt32(BodySprite.Time) - FirstTime);
			return Into < 43u ? OtherStop : Stop;
		}
		return Current == Stop || Current == OtherStop ? Current : Stop;
	}

	std::array<float, 4> FTroll::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	std::array<float, 2> FTroll::HopBackSpeed() const
	{
		return {Parameters.Float(Parameter::BackstepSpeedX), -Parameters.Float(Parameter::BackstepSpeedY)};
	}

	FMoveSpeeds FTroll::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), 0.4f, 0.2f};
	}

	FMoveSpeeds FTroll::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), 1.2f, 0.2f};
	}

	float FTroll::RunFrom() const
	{
		return Parameters.Float(Parameter::RangeLong);
	}

	int32 FTroll::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleTime));
	}

	bool FTroll::MayChooseAfter(uint16 Number) const
	{
		return FRefinedEnemy::MayChooseAfter(Number) || Number == TrollAction::Surface;
	}

	void FTroll::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == TrollShot::RollingSnowball)
		{
			// The big snowball in its own body, at half its size; struck back, it comes back as itself.
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x50;
			Look.Poses[4] = 0x52;
			Look.Poses[5] = 0x52;
			Look.Poses[7] = 0x52;
			Look.ReflectKind = TrollShot::RollingSnowball;
			Look.Scale = {0.5f, 0.5f};
		}
		else if (Kind == TrollShot::ThrownSnowball)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x57;
			Look.Poses[4] = 0x58;
			Look.Poses[5] = 0x58;
			Look.Poses[6] = 0x58;
			Look.Poses[7] = 0x58;
		}
	}

	int32 FTroll::Choose(const FTargetMeasure& Of)
	{
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		// More often than not, whatever the gap, the rolling snowball.
		if (Random.Next() % 100u < 60u)
		{
			return TrollAction::Roll;
		}
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		Combat::FWeightedChoices Choices;
		// Far above or below, it throws or dives; past its limit height, it dives.
		const auto AddAcrossHeights = [&]
		{
			if (Limit <= Of.Height)
			{
				Choices.Add(ObjectAction::Walk, 0x4CCC);
				Choices.Add(TrollAction::Dive, 0xB332);
			}
			else
			{
				Choices.Add(TrollAction::Throw, 0x7FFF);
				Choices.Add(ObjectAction::Walk, 0x4CCC);
				Choices.Add(TrollAction::Dive, 0x3333);
			}
		};
		if (Of.Gap < Short)
		{
			if (Far <= Of.Height)
			{
				if (Limit <= Of.Height)
				{
					Choices.Add(TrollAction::Dive, 0x7FFF);
					Choices.Add(EnemyAction::HopBack, 0x7FFF);
				}
				else
				{
					Choices.Add(TrollAction::Upper, 0xB332);
					Choices.Add(EnemyAction::HopBack, 0x4CCC);
				}
			}
			else
			{
				Choices.Add(TrollAction::Punch, 0x4CCC);
				Choices.Add(TrollAction::Upper, 0x7FFF);
			}
		}
		else if (Of.Gap < Middle)
		{
			if (Far <= Of.Height)
			{
				AddAcrossHeights();
			}
			else
			{
				Choices.Add(TrollAction::Throw, 0x4CCC);
				Choices.Add(ObjectAction::Walk, 0x3333);
			}
		}
		else if (Long <= Of.Gap)
		{
			Choices.Add(ObjectAction::Walk, 0x7FFF);
			Choices.Add(TrollAction::Dive, 0x7FFF);
		}
		else if (Far <= Of.Height)
		{
			AddAcrossHeights();
		}
		else
		{
			Choices.Add(TrollAction::Stamp, 0x3333);
			Choices.Add(TrollAction::Throw, 0x4CCC);
			Choices.Add(ObjectAction::Walk, 0x3333);
		}
		return Choices.Pick(Random);
	}

	bool FTroll::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure);
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// Within its short range it backs off to between its middle and long ranges; else it walks right up.
			const auto Bounds = Ranges();
			float Distance = 0.0f;
			if (Measure.Gap <= Bounds[1])
			{
				Distance = Combat::RandomBetween(Random, Bounds[2], Bounds[3]);
			}
			return OrderWalk(Distance, *Target, false);
		}
		case TrollAction::Throw:
		case TrollAction::Roll:
			Point = Measure.Centre;
			break;
		case TrollAction::Stamp:
		case TrollAction::Dive:
			Point = Measure.Ground;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FTroll::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		switch (Number)
		{
		case TrollAction::Punch:
			if (Punch())
			{
				EndAction(0);
			}
			return;
		case TrollAction::Upper:
			AttackId = UpperAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::UpperSpeed), 0.5f, Level, 0x49, 0x4A, 0x4B, -1, -1,
					false))
			{
				EndAction(0);
			}
			return;
		case TrollAction::Stamp:
		{
			// A leap onto its point, stamping as it lands.
			const std::array<float, 2> Leap = LeapSpeedTo(Parameters.Float(Parameter::StampSpeed), Pull,
				Body.Motion.Position, Point);
			if (LeapAttack(Pull, Level, 0x3B, 0x3C, 0x3C, 0x3D, 0x3E, Leap, -1, StampAttack, -1))
			{
				EndAction(0);
			}
			return;
		}
		case TrollAction::Throw:
			Throw();
			return;
		case TrollAction::Roll:
			Roll();
			return;
		case TrollAction::Dive:
			if (Burrow(Level, 0x37, static_cast<int32>(Parameters.Float(Parameter::DiveWait))))
			{
				Request(TrollAction::Surface);
			}
			return;
		case TrollAction::Surface:
			Surface();
			return;
		default:
			return;
		}
	}

	bool FTroll::Punch()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 2))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			AttackId = PunchAttack;
			return AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x44, 0x45, 0x47, -1, -1, false);
		default:
			return false;
		}
	}

	void FTroll::Throw()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::Weightless;
		if (AttackSequence(1.5f, 0.0f, 0.5f, Level, 0x54, 0x55, 0x56, -1, -1, false))
		{
			EndAction(0);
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
		// It sets itself on the director's target anew; that target's centre when it stands ahead between its middle
		// and long ranges, else its point.
		Engaged = Target;
		if (Engaged != nullptr && Engaged->CanBeTargeted())
		{
			const float Across = DistanceAcrossTo(Engaged->Body.Motion.Position[0]);
			if (LiesAhead(Engaged->Body.Motion.Position[0]))
			{
				const float Middle = Parameters.Float(Parameter::RangeMiddle);
				const float Long = Parameters.Float(Parameter::RangeLong);
				const bool bBetween = Long <= Middle ? (Across <= Middle && Long <= Across)
					: (Middle <= Across && Across <= Long);
				if (bBetween)
				{
					Point = Engaged->DamageCentre();
				}
			}
		}
		// Lobbed onto it at its kind's speed, which it keeps whatever the leap asks.
		const FShotRecord* Record = FindShot(TrollShot::ThrownSnowball);
		const float Pace = Record != nullptr ? Record->Speed() : 10.0f;
		const std::array<float, 2> Way = LeapSpeedTo(Pace, Pull, *Hand, Point);
		if (FRefinedShot* Snowball = LaunchShot(TrollShot::ThrownSnowball, *Hand, Way, 0))
		{
			const float Speed = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
			Snowball->SetSpeeds(Speed, 0.0f, Speed);
		}
	}

	void FTroll::Roll()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::Weightless;
		if (AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x4D, 0x4E, 0x4F, -1, -1, false))
		{
			EndAction(0);
		}
		// Sent along the ground the way it faces, a little up.
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
			{
				LaunchShot(TrollShot::RollingSnowball, *Hand, {FacingX, -0.3f}, 0);
			}
		}
	}

	void FTroll::Surface()
	{
		constexpr uint32 Level = 1;
		if (Sequence.OnEntry(0, true))
		{
			// Beside a live target, a draw between its short and long ranges to one side or the other (in whole
			// steps); without one, where it went down.
			std::array<float, 2> There = Body.Motion.Position;
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				const auto Bounds = Ranges();
				const float Distance = Combat::RandomBetween(Random, Bounds[1], Bounds[3]);
				const auto& Theirs = Engaged->Body.Motion.Position;
				const int32 Whole = Simulation::TruncateToInt32(Distance);
				const int32 Offset = (Random.Next() & 1u) != 0 ? Whole : -Whole;
				There = {NearerX(Body.Motion.Position[0], static_cast<float>(Offset) + Theirs[0]), Theirs[1]};
			}
			Body.Motion.Position = There;
		}
		ObjectFlags[0] |= Object::KeepsToFloor;
		if (Emerge(Level, 0x38, -1, 0, true))
		{
			EndAction(0);
		}
	}

	bool FTroll::CounterStep(uint32 Level)
	{
		AttackId = CounterAttack();
		return AttackSequence(1.0f, Parameters.Float(Parameter::UpperSpeed), 0.5f, Level, 0x49, 0x4A, 0x4B, -1, -1, false);
	}
}
