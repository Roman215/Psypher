#include "Simulation/Enemies/Salamander.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** SALAMANDER.*: its idle, its bite's wind-up rate, its crouches, its breath, its dive, its leap, its ranges and
		 * heights; then the larger one's (E_*): its scale, its run distance, crouches, breath, leap, ranges and heights. */
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0xE00, BiteRate = 0xE01, UpperCharge = 0xE02;
			constexpr std::size_t BreathCharge = 0xE03, BreathTime = 0xE04, DiveWait = 0xE05, BounceOutWait = 0xE06;
			constexpr std::size_t SmashPace = 0xE07;
			constexpr std::size_t RangeNearest = 0xE08, RangeShort = 0xE09, RangeMiddle = 0xE0A, RangeLong = 0xE0B;
			constexpr std::size_t FarHeight = 0xE0C, LimitHeight = 0xE0D;
			constexpr std::size_t LargeScale = 0xE0E, LargeRunFrom = 0xE0F, LargeUpperCharge = 0xE10;
			constexpr std::size_t LargeBreathCharge = 0xE11, LargeBreathTime = 0xE12, LargeSmashPace = 0xE13;
			constexpr std::size_t LargeRangeNearest = 0xE14, LargeRangeShort = 0xE15, LargeRangeMiddle = 0xE16;
			constexpr std::size_t LargeRangeLong = 0xE17, LargeFarHeight = 0xE18, LargeLimitHeight = 0xE19;
		}

		/** Its attacks, the plain one's and the larger one's: the bite, the upward bite, the coming up, the leap's
		 * landing, the breath. */
		constexpr int32 BiteAttacks[] = {0x56E, 0x575}, UpperAttacks[] = {0x56F, 0x576}, BounceOutAttacks[] = {0x570, 0x577};
		constexpr int32 SmashAttacks[] = {0x571, 0x578}, BreathAttacks[] = {0x572, 0x579};
		/** The box of its mouth, from which it spits; the gravity its spit and its leap fly under. */
		constexpr uint32 MouthBox = 3;
		constexpr float Pull = 0.7f;
		/** The plain one's run distance; its run's slowing (none: it stops at once). */
		constexpr float PlainRunFrom = 400.0f, RunSlowing = 100000.0f;
		/** Its zone 0: just ahead of it and above. */
		constexpr std::array<float, 4> UpperZone{-30.0f, -150.0f, 150.0f, 0.0f};

		/** Its fidgets as it idles, and their weights. */
		constexpr int32 Fidgets[] = {1, 2, 3};
		constexpr int32 FidgetWeights[] = {0x4CCC, 0x4CCC, 0x4CCC};

		/** Its animations by request (-1: none). */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 0}, {10001, 0x15}, {10002, 6}, {10003, 5}, {10004, 7}, {10005, 8}, {10012, 10}, {10013, 9},
			{10014, 0xB}, {10015, 0xC}, {10016, 0x32}, {10017, 0x33}, {10018, 0x34}, {10019, 0x37}, {10020, 0x35},
			{10021, 0x16}, {10022, 0x17}, {10023, 0x18}, {10029, 0x1B}, {10050, 0x1D}, {10051, 0x1E}, {10058, 0x4C},
			{10059, 0x4D}, {10060, 0x4E}, {10061, 0x1D}, {10062, 4}, {10063, 0x43}, {20006, 0x2E}, {20007, 0x2F},
			{20008, 0x37}, {20009, 0x30},
		};
	}

	FSalamander::FSalamander(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
		if (Large())
		{
			const float Scale = Parameters.Float(Parameter::LargeScale);
			DrawScale = {Scale, Scale};
		}
	}

	int32 FSalamander::MapAnimation(int32 Request)
	{
		// One pose while it has hit points, another once it has none.
		if (Request == 10028)
		{
			return HitPoints != 0 ? 0x19 : 0x1A;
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

	std::array<float, 4> FSalamander::Ranges() const
	{
		if (Large())
		{
			return {Parameters.Float(Parameter::LargeRangeNearest), Parameters.Float(Parameter::LargeRangeShort),
				Parameters.Float(Parameter::LargeRangeMiddle), Parameters.Float(Parameter::LargeRangeLong)};
		}
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	float FSalamander::RunFrom() const
	{
		return Large() ? Parameters.Float(Parameter::LargeRunFrom) : PlainRunFrom;
	}

	int32 FSalamander::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	FMoveSpeeds FSalamander::RunSpeeds() const
	{
		FMoveSpeeds Speeds = FRefinedEnemy::RunSpeeds();
		Speeds.Deceleration = RunSlowing;
		return Speeds;
	}

	const std::array<float, 4>* FSalamander::Zone(int32 Index) const
	{
		return Index == 0 ? &UpperZone : nullptr;
	}

	bool FSalamander::IdleStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its idle pose until past half its frames with the pose run through, or its track has turned back: then a
			// fidget.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(MapAnimation(10000));
			}
			if ((static_cast<float>(IdleFrames) * 0.5f < static_cast<float>(Sequence.Ages()[Level]) && AnimationEnded())
				|| BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return true;
		case 1:
			// A fidget, by a draw; the idle waits for it to end.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Combat::WeightedPick(Random, Fidgets, FidgetWeights, 0xE664));
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 0);
			}
			return false;
		default:
			return false;
		}
	}

	bool FSalamander::GetUpStep(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its target close ahead and above, it rises into its upward bite; else it gets up.
			Sequence.SetStep(Level, TargetInZone(Engaged, 0) ? 2 : 1);
			return false;
		case 1:
			return FRefinedEnemy::GetUpStep(Level + 1);
		case 2:
			AttackId = UpperAttacks[Large() ? 1 : 0];
			return AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, -1, 0x1C, 0x13, -1, -1, false);
		default:
			return false;
		}
	}

	void FSalamander::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != SalamanderShot::Spit && Kind != SalamanderShot::LargeSpit)
		{
			return;
		}
		// Its spit flies in its own body, at its scale.
		Look = FShotLook{};
		Look.Animations = &Animations;
		Look.Poses[2] = 0x1F;
		Look.Poses[3] = 0x20;
		Look.Poses[4] = 0x23;
		Look.Poses[7] = 0x24;
		Look.Scale = DrawScale;
	}

	int32 FSalamander::Choose(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2];
		const float Gap = Of.Gap, Rise = Of.Height;
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		constexpr int32 Walk = ObjectAction::Walk, Turn = ObjectAction::Turn, HopBack = EnemyAction::HopBack;
		if (Of.bBehind)
		{
			if (Gap < Short)
			{
				constexpr int32 Choices[] = {Turn, Walk};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			return Turn;
		}
		if (Gap < Nearest)
		{
			if (Far <= Rise)
			{
				return -1;
			}
			constexpr int32 Choices[] = {SalamanderAction::Bite, HopBack, SalamanderAction::Upper};
			constexpr int32 Weights[] = {0x9999, 0x4CCC, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		if (Gap < Short)
		{
			if (Far <= Rise)
			{
				return -1;
			}
			constexpr int32 Choices[] = {HopBack, SalamanderAction::Upper, -1};
			constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xE664);
		}
		if (Gap < Middle && (Rise < Far || Rise < Limit))
		{
			constexpr int32 Choices[] = {Walk, SalamanderAction::Spit, -1};
			constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		return Random.Next() % 100 < 50 ? Walk : -1;
	}

	int32 FSalamander::ChooseLarge(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Gap = Of.Gap, Rise = Of.Height;
		// The original reads its far height again where its limit height is meant, so a target far above it is taken as
		// beyond the limit; the fix reads its limit.
		const float Far = Parameters.Float(Parameter::LargeFarHeight);
		const float Limit = Parameters.Float(Settings().SalamanderLimit == ESalamanderLimit::Limit
			? Parameter::LargeLimitHeight : Parameter::LargeFarHeight);
		constexpr int32 Walk = ObjectAction::Walk, Turn = ObjectAction::Turn;
		constexpr int32 Dive = SalamanderAction::Dive;
		if (Of.bBehind)
		{
			constexpr int32 Choices[] = {Turn, Dive};
			constexpr int32 Weights[] = {0xCCCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (Gap < Nearest)
		{
			if (Far <= Rise)
			{
				return -1;
			}
			constexpr int32 Choices[] = {SalamanderAction::Bite, SalamanderAction::Upper};
			constexpr int32 Weights[] = {0x9999, 0x6666};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (Gap < Short)
		{
			if (Far <= Rise)
			{
				return -1;
			}
			constexpr int32 Choices[] = {SalamanderAction::Upper, Dive, SalamanderAction::FireBreath};
			constexpr int32 Weights[] = {0xB332, 0x3333, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		const bool bWithin = Gap < Middle;
		if (bWithin || Gap < Long)
		{
			if (Rise < Far)
			{
				if (bWithin)
				{
					constexpr int32 Choices[] = {SalamanderAction::Spit, Walk, SalamanderAction::FireBreath};
					constexpr int32 Weights[] = {0x7FFF, 0x3333, 0x1999};
					return Combat::WeightedPick(Random, Choices, Weights, 0xCCCB);
				}
				constexpr int32 Choices[] = {Walk, SalamanderAction::Smash, Dive};
				constexpr int32 Weights[] = {0x9999, 0x4CCC, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			if (Limit <= Rise)
			{
				constexpr int32 Choices[] = {Walk, Dive};
				constexpr int32 Weights[] = {0xCCCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			if (bWithin)
			{
				constexpr int32 Choices[] = {SalamanderAction::Spit, Walk};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
		}
		constexpr int32 Choices[] = {Walk, Dive};
		constexpr int32 Weights[] = {0xB332, 0x4CCC};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
	}

	bool FSalamander::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Large() ? ChooseLarge(Measure) : Choose(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
			// Within its short range it walks out to its long; short of its middle, right up to its target; else to
			// within its short.
			return OrderWalk(Measure.Gap <= Short ? Long : Measure.Gap < Middle ? 0.0f : Short, *Target, false);
		case SalamanderAction::Spit:
			Point = Measure.Centre;
			break;
		case SalamanderAction::Smash:
			Point = Measure.Place;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FSalamander::ClassAction(uint16 Number)
	{
		const int32 Size = Large() ? 1 : 0;
		bool bDone = false;
		switch (Number)
		{
		case SalamanderAction::Bite:
			AttackId = BiteAttacks[Size];
			bDone = AttackSequence(Parameters.Float(Parameter::BiteRate), 0.0f, 0.5f, 1, 0x2B, 0x2C, 0x2D, -1, -1, false);
			break;
		case SalamanderAction::Upper:
			bDone = UpperBite(Parameters.Int(Large() ? Parameter::LargeUpperCharge : Parameter::UpperCharge));
			break;
		case SalamanderAction::Spit:
			if (SpitSteps())
			{
				EndAction(0);
			}
			SpitShot();
			return;
		case SalamanderAction::FireBreath:
			bDone = Breathe(Parameters.Int(Large() ? Parameter::LargeBreathCharge : Parameter::BreathCharge),
				Parameters.Int(Large() ? Parameter::LargeBreathTime : Parameter::BreathTime));
			break;
		case SalamanderAction::Dive:
			// Under the ground a while, then up beneath its target.
			if (Burrow(1, 0x41, Parameters.Int(Parameter::DiveWait)))
			{
				Request(SalamanderAction::BounceOut);
			}
			return;
		case SalamanderAction::BounceOut:
			BounceOut();
			return;
		case SalamanderAction::Smash:
		{
			const float Pace = Parameters.Float(Large() ? Parameter::LargeSmashPace : Parameter::SmashPace);
			const std::array<float, 2> Leap = LeapSpeedTo(Pace, Pull, Body.Motion.Position, Point);
			bDone = LeapAttack(Pull, 1, 0x39, 0x3A, 0x3A, 0x3B, 0x3C, Leap, -1, SmashAttacks[Size], -1);
			break;
		}
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FSalamander::Upper(uint32 Level, int32 Frames)
	{
		ObjectFlags[0] |= Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				if (Frames < 1)
				{
					Sequence.SetStep(Level, 1);
					return false;
				}
				SetAnimation(0x11);
			}
			// Crouched, a strike does not flinch it.
			ObjectFlags[0] |= Object::Lying;
			if (BodySprite.MainTrackTurnedBack() && static_cast<uint32>(Frames) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x12);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x13);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FSalamander::UpperBite(int32 Frames)
	{
		AttackId = UpperAttacks[Large() ? 1 : 0];
		return Upper(1, Frames);
	}

	bool FSalamander::Breathe(int32 Charge, int32 Time)
	{
		AttackId = BreathAttacks[Large() ? 1 : 0];
		ObjectFlags[1] |= Object1::Weightless;
		return AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x47, 0x48, 0x49, Charge, Time, false);
	}

	bool FSalamander::SpitSteps()
	{
		return AttackSequence(1.0f, 0.0f, 0.5f, 1, 0xD, 0xF, 0x10, -1, -1, false);
	}

	void FSalamander::SpitShot()
	{
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Mouth = BoxCorner(MouthBox, 0);
		if (!Mouth)
		{
			return;
		}
		// Spat onto its point at its kind's speed, which it keeps whatever the leap asks.
		const int32 Kind = Large() ? SalamanderShot::LargeSpit : SalamanderShot::Spit;
		const FShotRecord* Record = FindShot(Kind);
		const float Pace = Record != nullptr ? Record->Speed() : 10.0f;
		const std::array<float, 2> Way = LeapSpeedTo(Pace, Pull, *Mouth, Point);
		if (FRefinedShot* Spat = LaunchShot(Kind, *Mouth, Way, 0))
		{
			const float Speed = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
			Spat->SetSpeeds(Speed, 0.0f, Speed);
		}
	}

	void FSalamander::BounceOut()
	{
		if (Sequence.OnEntry(0, true))
		{
			// It comes up where its target stands (the nearer way round), else where it went down.
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				const auto& There = Engaged->Body.Motion.Position;
				Body.Motion.Position = {NearerX(Body.Motion.Position[0], There[0]), There[1]};
			}
		}
		AttackId = BounceOutAttacks[Large() ? 1 : 0];
		if (Emerge(1, 0x43, 0x42, Parameters.Int(Parameter::BounceOutWait), true))
		{
			EndAction(0);
		}
	}
}
