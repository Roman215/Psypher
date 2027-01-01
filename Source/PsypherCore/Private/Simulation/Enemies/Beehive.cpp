#include "Simulation/Enemies/Beehive.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** BEEHIVE.H_* (the hive's) and BEEHIVE.B_* (the bee's). */
		namespace Parameter
		{
			constexpr std::size_t HiveHeight = 0xFA3, HiveHeightSpread = 0xFA4, CrackShare = 0xFA5, BreakShare = 0xFA6;
			constexpr std::size_t MostBees = 0xFA7, BeeEvery = 0xFA8, BeeEveryBurning = 0xFA9, BeeCycle = 0xFAA;
			constexpr std::size_t BeeSpeed = 0xFAB;
			constexpr std::size_t IdleTime = 0xFAC, WaftStep = 0xFAD, WaftStepBurning = 0xFAE;
			constexpr std::size_t BeeHeight = 0xFAF, BeeHeightSpread = 0xFB0;
			constexpr std::size_t MoveSpeed = 0xFB1, MoveAccel = 0xFB2, MoveDecel = 0xFB3;
			constexpr std::size_t DashSpeed = 0xFB4, DashAccel = 0xFB5, DashDecel = 0xFB6;
			constexpr std::size_t ThrustStart = 0xFB7, ThrustSpeed = 0xFB8, ThrustDecel = 0xFB9;
			constexpr std::size_t RangeNearest = 0xFBA, RangeShort = 0xFBB, RangeMiddle = 0xFBC, RangeLong = 0xFBD;
			constexpr std::size_t FarHeight = 0xFBE, LimitHeight = 0xFBF;
		}

		/** The bee's thrust's attack. */
		constexpr int32 ThrustAttack = 0x9E;
		/** It cannot be held (the second word's first bit). */
		constexpr uint32 Unholdable = 1u << 0;

		/** A draw among equally weighed poses, its remainder taken by the weights' total. */
		template <std::size_t Count>
		int32 DrawPose(Simulation::FMersenneTwister& Random, const int32 (&Poses)[Count], int32 Weight, uint32 Total)
		{
			int32 Weights[Count];
			std::fill(std::begin(Weights), std::end(Weights), Weight);
			return Combat::WeightedPick(Random, Poses, Weights, Total);
		}

		bool Between(float Value, float One, float Other)
		{
			return std::min(One, Other) <= Value && Value <= std::max(One, Other);
		}
	}

	// The hive.

	FBeehive::FBeehive(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within its spread.
		const float Spread = Parameters.Float(Parameter::HiveHeightSpread);
		Height = Parameters.Float(Parameter::HiveHeight) + Combat::RandomBetween(Random, -Spread, Spread);
	}

	int32 FBeehive::MapAnimation(int32 Request)
	{
		// Each pose whole, cracked and broken.
		int32 Poses[3]{};
		switch (Request)
		{
		case 10000:
			Poses[0] = 0x14, Poses[1] = 0x20, Poses[2] = 0x28;
			break;
		case 10001:
			Poses[0] = 0x1A, Poses[1] = 0x23, Poses[2] = 0x2E;
			break;
		case 10030:
			Poses[0] = 0x1D, Poses[1] = 0x26, Poses[2] = 0x2F;
			break;
		case 10050:
		case 10061:
			Poses[0] = 0x1E, Poses[1] = 0x27, Poses[2] = 0x30;
			break;
		default:
			return -1;
		}
		return Broken == 1 ? Poses[1] : (Broken == 2 ? Poses[2] : Poses[0]);
	}

	void FBeehive::ClassBeforeStep()
	{
		ObjectFlags[0] |= Object::NoPush;
		ObjectFlags[1] |= Unholdable | Object1::Anchored | Object1::Weightless | Object1::KeepsFacing
			| Object1::KeepsFacingDown;
		SendBees();
	}

	bool FBeehive::IdleStep(uint32 Level)
	{
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			// Broken it shudders; whole or cracked, while it has bees to send and does not burn, it stirs; else it
			// hangs still.
			int32 Pose = MapAnimation(10000);
			const bool bStirs = !HasEffect(EffectKind::Burn) && 0 < BeeFrames;
			if (Broken == 2)
			{
				constexpr int32 Shudders[] = {0x29, 0x2A, 0x2B, 0x2C, 0x2D};
				Pose = DrawPose(Random, Shudders, 0x3333, 0xFFFF);
			}
			else if (Broken == 1)
			{
				if (bStirs)
				{
					constexpr int32 Stirs[] = {0x21, 0x22};
					Pose = DrawPose(Random, Stirs, 0x7FFF, 0xFFFE);
				}
			}
			else if (Broken == 0 && bStirs)
			{
				constexpr int32 Stirs[] = {0x15, 0x16, 0x17, 0x18, 0x19};
				Pose = DrawPose(Random, Stirs, 0x3333, 0xFFFF);
			}
			SetAnimation(Pose);
		}
		// Each time its pose comes round, another.
		if (BodySprite.MainTrackTurnedBack())
		{
			Sequence.SetStep(Level, 0);
		}
		return false;
	}

	void FBeehive::ActionChanging(uint16 Next)
	{
		// Struck, its count starts again, and as its hit points fall it cracks, then breaks.
		if (Next != ObjectAction::Flinch)
		{
			return;
		}
		RestartBees();
		if (Broken == 1)
		{
			if (HitPointShare() <= Parameters.Float(Parameter::BreakShare))
			{
				Broken = 2;
			}
		}
		else if (Broken == 0 && HitPointShare() <= Parameters.Float(Parameter::CrackShare))
		{
			Broken = 1;
		}
	}

	void FBeehive::EffectMade(FAttachedEffect& Effect)
	{
		// Set alight, its count starts again (at its burning pace).
		if (Effect.Kind() == EffectKind::Burn)
		{
			RestartBees();
		}
	}

	void FBeehive::RestartBees()
	{
		BeeFrames = static_cast<int32>(Parameters.Float(Parameter::BeeCycle));
	}

	void FBeehive::SendBees()
	{
		if (HitPoints == 0 || 1 < Broken)
		{
			return;
		}
		const bool bBurning = HasEffect(EffectKind::Burn);
		const int32 Every = static_cast<int32>(Parameters.Float(bBurning ? Parameter::BeeEveryBurning : Parameter::BeeEvery));
		// Run out (or never begun), its count starts again.
		const int32 Left = BeeFrames;
		if (Left <= 1)
		{
			RestartBees();
			return;
		}
		BeeFrames = Left - 1;
		// A bee each time its count comes round, while fewer than its most are about.
		if ((Left - 1) % Every != 0 || Objects == nullptr)
		{
			return;
		}
		const int32 Most = static_cast<int32>(Parameters.Float(Parameter::MostBees));
		if (static_cast<uint32>(Most) <= static_cast<uint32>(Objects->Count(FBee::Type, 0)))
		{
			return;
		}
		FRefinedEnemy* Bee = Objects->MakeActor(FBee::Type, 0, *this, DamageCentre(), FacingX);
		if (Bee == nullptr)
		{
			return;
		}
		// Sent off backward, up or down by a draw, at its speed; a burning hive's bee burns.
		const float Back = FacingX, Rise = Combat::RandomBetween(Random, -1.0f, 1.0f);
		std::array<float, 2> Speed{0.0f, 0.0f};
		const float Length = std::sqrt(Back * Back + Rise * Rise);
		if (1.1920929e-07f <= Length)
		{
			const float Scale = Parameters.Float(Parameter::BeeSpeed) / Length;
			Speed = {Scale * -Back, Rise * Scale};
		}
		Bee->SetVelocity(Speed);
		if (bBurning)
		{
			FHitRecord Hit;
			Bee->AddStatus(StatusNumber::Burn, 100.0f, 100.0f, 0.0f, Hit);
		}
		Bee->bReleasesNoPhozons = true;
	}

	// The bee.

	FBee::FBee(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within its spread.
		const float Spread = Parameters.Float(Parameter::BeeHeightSpread);
		Height = Parameters.Float(Parameter::BeeHeight) + Combat::RandomBetween(Random, -Spread, Spread);
	}

	int32 FBee::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000:
		case 10004:
		case 10009:
		case 10014:
			return 3;
		case 10001:
		case 10021:
			return 6;
		case 10030:
			return 0x10;
		case 10050:
		case 10061:
			return 0x11;
		case 10051:
			return 0x12;
		case 10063:
			// Its pose out of the hive, for one a hive made.
			return Maker != nullptr ? 5 : -1;
		default:
			return -1;
		}
	}

	std::array<float, 4> FBee::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	int32 FBee::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::IdleTime);
	}

	int32 FBee::ChoosePart(int32 StageLevel) const
	{
		return StageLevel < 2 ? 1 : (StageLevel < 3 ? 2 : 0);
	}

	FMoveSpeeds FBee::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveAccel),
			Parameters.Float(Parameter::MoveDecel)};
	}

	FMoveSpeeds FBee::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashAccel),
			Parameters.Float(Parameter::DashDecel)};
	}

	bool FBee::Hovers() const
	{
		return Action() != BeeAction::Thrust && FRefinedEnemy::Hovers();
	}

	float FBee::HoverStep() const
	{
		return Parameters.Float(HasEffect(EffectKind::Burn) ? Parameter::WaftStepBurning : Parameter::WaftStep);
	}

	bool FBee::DownPhases(uint32 Level)
	{
		return FloatingDown(Level, MapAnimation(10021), true);
	}

	void FBee::ClassBeforeStep()
	{
		ObjectFlags[0] |= Object::NoPush;
	}

	bool FBee::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Limit = Parameters.Float(Parameter::LimitHeight);
		// Its part's chances in a hundred: to thrust when it may, to idle when near.
		const uint32 ThrustChance = Part == 1 ? 60u : 100u;
		const uint32 IdleChance = Part == 0 ? 20u : 50u;
		if (!Measure.bBehind && Measure.Gap <= Short && Measure.Height <= Limit && Random.Next() % 100u < ThrustChance)
		{
			Point = Measure.Centre;
			Request(BeeAction::Thrust);
			return true;
		}
		if (Measure.Gap <= Middle && Random.Next() % 100u < IdleChance)
		{
			return false;
		}
		// To and fro: a draw within its short range, or, already within it, out to between its middle and long.
		float Distance = Combat::RandomBetween(Random, 0.0f, Short);
		if (Measure.Gap <= Short)
		{
			Distance = Combat::RandomBetween(Random, Middle, Long);
		}
		return OrderWalk(Distance, *Target, false);
	}

	void FBee::ClassAction(uint16 Number)
	{
		if (Number == BeeAction::Thrust && Thrust(1, Point))
		{
			EndAction(0);
		}
	}

	bool FBee::Thrust(uint32 Level, std::array<float, 2> Goal)
	{
		ObjectFlags[0] |= Object::Repellable;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Beyond its long range across, or with the point behind it, level; ahead and below within its heights,
			// downward; ahead and above by its width or more, upward; else level.
			const float Long = Ranges()[3];
			const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
			const std::array<float, 2> Way = UnitWayTo(Goal);
			const float Across = DistanceAcrossTo(Goal[0]);
			const auto& Own = Body.Motion.Position;
			const float Down = StagePlaces::Distance(Own, {Own[0], Goal[1]}, StagePlaces::EMeasure::Down);
			uint16 Next = 2;
			if (Across <= Long && LiesAhead(Goal[0]))
			{
				if (0.0f < Way[1] && Between(Down, Far, Limit))
				{
					Next = 3;
				}
				else if (Way[1] < 0.0f && ScaledWidth() <= Down)
				{
					Next = 1;
				}
			}
			Sequence.SetStep(Level, Next);
			return false;
		}
		case 1:
			return ThrustAlong(Level + 1, -1.0f, 7, 8, 9);
		case 2:
			return ThrustAlong(Level + 1, 0.0f, 10, 11, 12);
		case 3:
			return ThrustAlong(Level + 1, 1.0f, 13, 14, 15);
		default:
			return false;
		}
	}

	bool FBee::ThrustAlong(uint32 Level, float Up, int32 WindUp, int32 Active, int32 End)
	{
		const float Speed = Parameters.Float(Parameter::ThrustSpeed), Slowing = Parameters.Float(Parameter::ThrustDecel);
		const auto Slow = [this, Slowing]
		{
			VelocityX = Ease(VelocityX, Slowing);
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Slowing);
			return std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(WindUp);
			}
			if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::ThrustStart))) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Active);
				const float Across = FacingX;
				const float Length = std::sqrt(Across * Across + Up * Up);
				std::array<float, 2> Sent{0.0f, 0.0f};
				if (1.1920929e-07f <= Length)
				{
					const float Scale = Speed / Length;
					Sent = {Across * Scale, Up == 0.0f ? Scale * 0.0f : (Up < 0.0f ? -Scale : Scale)};
				}
				SetVelocity(Sent);
			}
			AttackId = ThrustAttack;
			if (Slow() < Speed * 0.3f || Grounded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(End);
			}
			if (Slow() < 0.1f || Grounded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}
}
