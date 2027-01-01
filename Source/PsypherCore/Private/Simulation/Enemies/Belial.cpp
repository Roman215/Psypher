#include "Simulation/Enemies/Belial.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/DownKinds.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/BelialParameters.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BelialParameter;

	namespace
	{
		/** Its zones (left, top, right, bottom, facing right): about it, low ahead and high ahead. */
		constexpr std::array<float, 4> Zones[] = {{-1500.0f, -800.0f, 2000.0f, 50.0f}, {250.0f, -250.0f, 800.0f, 0.0f},
			{250.0f, -700.0f, 600.0f, -300.0f}};
		/** The rounds whose stages its poses and sand go by (Valentine's, Elrit's and Titania's), the boss rush, and the
		 * boss rush's stages (by their files' numbers) that take Valentine's and Titania's. */
		constexpr int32 ValentineRound = 1, ElritRound = 2, TitaniaRound = 8, BossRushRound = 10, RushValentineStage = 13,
			RushTitaniaStage = 14;
		/** The dust its belly holds after every step. */
		constexpr int32 DustHeld = 99;
		/** Items it eats: those it drinks (healing it), and the potions whose state it takes up instead. */
		constexpr int32 Drinks[] = {0x177, 0x17B, 0x17E};
		struct FTakenState
		{
			int32 Item;
			int32 Status;
		};
		constexpr FTakenState TakenStates[] = {{0x178, StatusNumber::Burn}, {0x18C, StatusNumber::Burn},
			{0x179, StatusNumber::Freeze}, {0x18D, StatusNumber::Freeze}, {0x181, StatusNumber::Poison},
			{0x18A, StatusNumber::Poison}, {0x189, StatusNumber::Stun}};
		/** The item kinds whose eating heals it (beside the potions' kind 6). */
		constexpr int32 PotionKind = 6, FoodKinds = 3, FruitKind = 0xE;
		/** A world item's definition kinds below 3 (the meals) and the fruits heal it a tenth of its hit points. */
		constexpr float HealShare = 0.1f;
	}

	FBelial::FBelial(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		DustEaten = static_cast<int32>(Parameters.Float(Parameter::DustFirstEaten));
		DiveWait = static_cast<int32>(Parameters.Float(Parameter::DiveInterval));
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FBelial::RoundSet() const
	{
		switch (Settings().Round)
		{
		case ValentineRound:
			return 0;
		case ElritRound:
			return 1;
		case TitaniaRound:
			return 2;
		case BossRushRound:
			return Settings().StageNumber == RushValentineStage ? 0
				: (Settings().StageNumber == RushTitaniaStage ? 2 : -1);
		default:
			return -1;
		}
	}

	bool FBelial::BlocksFall() const
	{
		return Settings().Round == TitaniaRound
			|| (Settings().Round == BossRushRound && Settings().StageNumber == RushTitaniaStage);
	}

	int32 FBelial::MapAnimation(int32 Request)
	{
		const int32 Set = RoundSet();
		// A pose kept for Valentine's round (and Elrit's own beside it, or none in the others) and a pose Elrit's
		// round has its own of.
		const auto FirstOnly = [Set](int32 First, int32 Second) { return Set == 0 ? First : (Set == 1 ? Second : -1); };
		const auto SecondOwn = [Set](int32 Pose, int32 Second) { return Set == 1 ? Second : Pose; };
		switch (Request)
		{
		case 10000: return 1;
		case 10001: return 0x17;
		case 10002: return 5;
		case 10003: return 4;
		case 10004: return 6;
		case 10005: return 7;
		case 10006: return 8;
		case 10007: return 10;
		case 10008: return 9;
		case 10009: return 0xB;
		case 10010: return 0xC;
		case 10011: return 0xD;
		case 10012: return 0xF;
		case 10013: return 0xE;
		case 10014: return 0x10;
		case 10015: return 0x11;
		case 10030: return 0x1B;
		case 10050: return 0x15;
		case 10051: return 0x16;
		case 10058: return 0x18;
		case 10059: return 0x19;
		case 10060: return 0x1A;
		case 10061: return 0x15;
		case 10062: return 3;
		// Its dive: into the sand, under it, and the sand's effect.
		case 20013: return 0x48;
		case 20014: return 0x49;
		case 20015: return FirstOnly(0x4A, 0x4B);
		// Its swim: off, along, turning, and its fourth.
		case 20016: return SecondOwn(0x4D, 0x51);
		case 20017: return SecondOwn(0x4E, 0x52);
		case 20018: return SecondOwn(0x4F, 0x53);
		case 20019: return SecondOwn(0x50, 0x54);
		// Its attacking swim: off, along, turning, ending; and the sand's effect of each.
		case 20020: return 0x56;
		case 20021: return 0x57;
		case 20022: return 0x58;
		case 20023: return 0x59;
		case 20024: return FirstOnly(0x5A, 0x5E);
		case 20025: return FirstOnly(0x5B, 0x5F);
		case 20026: return FirstOnly(0x5C, 0x60);
		case 20027: return FirstOnly(0x5D, 0x61);
		// Its burst out of the sand: its rise, its two bursts, its strike and its end; and the sand's effect.
		case 20028: return SecondOwn(99, 100);
		case 20029: return 0x67;
		case 20030: return 0x68;
		case 20031: return 0x69;
		case 20032: return 0x6A;
		case 20033: return FirstOnly(0x65, 0x66);
		default: return -1;
		}
	}

	const std::array<float, 4>* FBelial::Zone(int32 Index) const
	{
		return static_cast<uint32>(Index) < std::size(Zones) ? &Zones[Index] : nullptr;
	}

	std::array<float, 4> FBelial::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FBelial::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	FMoveSpeeds FBelial::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashGain),
			Parameters.Float(Parameter::DashSlowing)};
	}

	float FBelial::RunFrom() const
	{
		return Parameters.Float(Parameter::DashFrom);
	}

	int32 FBelial::IdleChoiceFrames(uint16) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleFrames));
	}

	bool FBelial::MayChooseAfter(uint16 Ended) const
	{
		// Its vacuum and its burrow end ready to choose again.
		return FRefinedEnemy::MayChooseAfter(Ended) || (Ended | 4u) == BelialAction::Burrow;
	}

	void FBelial::AfterStep()
	{
		// The force zones leave it where it is; its belly holds its dust whatever it has spewed or eaten; its dive's
		// wait runs down.
		ObjectFlags[1] |= Object1::Anchored;
		DustEaten = DustHeld;
		if (0 < DiveWait)
		{
			--DiveWait;
		}
	}

	void FBelial::ActionChanging(uint16)
	{
		// Its vacuum's sand ends with whatever action it was in.
		for (FStageEffect* Effect : VacuumEffects)
		{
			if (Effect != nullptr)
			{
				Effect->PlayFrames = 1;
			}
		}
	}

	void FBelial::DressShot(int32 Kind, FShotLook& Look)
	{
		using namespace BelialShot;
		const auto Own = [this, &Look](int32 Flying, int32 Landed)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = Flying;
			Look.Poses[7] = Landed;
		};
		const auto Common = [this, &Look](int32 Flying)
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = Flying;
		};
		switch (Kind)
		{
		case DustBall:
			// Its dust ball, bouncing, turned back as the struck ball, which breaks into dust; its belly emptied.
			Own(0x34, -1);
			Look.Bounce.bLands = true;
			Look.Bounce.Bounces = static_cast<int32>(Parameters.Float(Parameter::BallBounces));
			Look.Bounce.Across = Parameters.Float(Parameter::BallBounceAcross);
			Look.Bounce.Up = Parameters.Float(Parameter::BallBounceUp);
			Look.Gravity = Parameters.Float(Parameter::BallGravity);
			Look.ReflectKind = StruckBall;
			Look.Pieces = static_cast<int32>(Parameters.Float(Parameter::BallDust));
			DustEaten = 0;
			return;
		case Dust:
		case StruckDust:
		{
			// One of seven grains, bouncing; a plain one turned back as a struck one, and counted about the stage.
			const uint32 Grain = Random.Next() % 7u;
			Own(static_cast<int32>(Grain * 2u + 0x35u), static_cast<int32>(Grain * 2u + 0x36u));
			Look.Bounce.bLands = true;
			Look.Bounce.Bounces = Parameters.Int(Parameter::DustBounces);
			Look.Bounce.Across = Parameters.Float(Parameter::DustBounceAcross);
			Look.Bounce.Up = Parameters.Float(Parameter::DustBounceUp);
			Look.Gravity = Parameters.Float(Parameter::DustGravity);
			if (Kind == Dust)
			{
				Look.ReflectKind = StruckDust;
				++DustOut;
			}
			return;
		}
		case Shock:
			Common(0);
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x2B;
			return;
		case Sonic:
			Common(0x8E);
			Look.Scale = std::array<float, 2>{Parameters.Float(Parameter::SonicScale),
				Parameters.Float(Parameter::SonicScale)};
			return;
		case Wave:
			Common(0);
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x2D;
			Look.Scale = std::array<float, 2>{1.5f, 1.5f};
			return;
		case Block:
		{
			const uint32 Piece = Random.Next() % 3u;
			Own(static_cast<int32>(Piece * 2u + 0x72u), static_cast<int32>(Piece * 2u + 0x73u));
			return;
		}
		default:
			return;
		}
	}

	int32 FBelial::ChooseByMeasure(const FTargetMeasure& Of) const
	{
		using namespace BelialAction;
		const auto Bounds = Ranges();
		const float Share = HitPointShare();
		// Its dive: in Valentine's, Elrit's and Titania's rounds (the boss rush's stages that take Valentine's and
		// Titania's), not where the blocks fall, hurt enough and its last dive's wait out.
		bool bDive = false;
		const int32 Round = Settings().Round;
		const bool bDivingRound = Round == ValentineRound || Round == ElritRound || Round == TitaniaRound
			|| (Round == BossRushRound
				&& (Settings().StageNumber == RushValentineStage || Settings().StageNumber == RushTitaniaStage));
		if (bDivingRound && !BlocksFall())
		{
			bDive = Share <= Parameters.Float(Parameter::DiveShare) && DiveWait == 0;
		}
		const bool bVacuum = Share <= Parameters.Float(Parameter::VacuumShare) && ChosenAfter != Vacuum;
		const bool bBall = Share <= Parameters.Float(Parameter::BallShare) && ChosenAfter != DustBall;
		const bool bSpew = Part != 2 && Share <= Parameters.Float(Parameter::SpewShare);
		const auto Chance = [this](uint32 InHundred) { return Random.Next() % 100u < InHundred; };
		if (Of.bBehind)
		{
			if (bDive && Of.Gap < Bounds[1] && Chance(20))
			{
				return Dive;
			}
			if (bVacuum && Of.Gap < Bounds[2] && Chance(20))
			{
				return Vacuum;
			}
			return ObjectAction::Turn;
		}
		if (Of.Gap < Bounds[1])
		{
			if (bVacuum && Chance(30))
			{
				return Vacuum;
			}
			if (bDive && Chance(30))
			{
				return Dive;
			}
			if (bSpew && Chance(40))
			{
				return Spew;
			}
			if (bBall && Chance(50))
			{
				return DustBall;
			}
			constexpr int32 Choices[] = {SideBite, DownBite, UpperTail, DownTail, Bites, Tackle, Smash};
			constexpr int32 Weights[] = {0x3333, 0x3333, 0x3333, 0x3333, 0x1999, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0x11997);
		}
		if (Of.Gap < Bounds[2])
		{
			if (bVacuum && Chance(30))
			{
				return Vacuum;
			}
			if (bSpew && Chance(40))
			{
				return Spew;
			}
			if (bBall && Chance(50))
			{
				return DustBall;
			}
			constexpr int32 Choices[] = {SideBite, Bites, Tackle};
			constexpr int32 Weights[] = {0x6666, 0x6666, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (Of.Gap < Bounds[3])
		{
			if (bVacuum && Chance(30))
			{
				return Vacuum;
			}
			if (bBall && Chance(50))
			{
				return DustBall;
			}
			constexpr int32 Choices[] = {ObjectAction::Walk, Tackle};
			constexpr int32 Weights[] = {0xCCCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (bDive)
		{
			return Dive;
		}
		constexpr int32 Choices[] = {ObjectAction::Walk, Tackle};
		constexpr int32 Weights[] = {0xB332, 0x4CCC};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
	}

	bool FBelial::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		const int32 Chosen = ChooseByMeasure(Of);
		const auto Bounds = Ranges();
		if (Chosen == -1)
		{
			return false;
		}
		if (Chosen == ObjectAction::Walk)
		{
			// A walk: from its middle range or nearer back to it; between them right up; from its long range on to its
			// short.
			float Distance = Bounds[2];
			if (Bounds[1] < Of.Gap)
			{
				Distance = Of.Gap < Bounds[3] ? 0.0f : Bounds[1];
			}
			return OrderWalk(Distance, *Engaged, false);
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FBelial::ZoneReached(const FForceZone&, FRefinedObject& Eaten)
	{
		// What its vacuum draws into its mouth it eats (but a player): an enemy, a sheep or a chicken, a meal or a fruit
		// heals it a tenth of its hit points; a potion it drinks, or takes up the state of.
		if (Eaten.IsPlayer())
		{
			return;
		}
		bool bHeals = (Eaten.AsShot() == nullptr && Eaten.IsEnemy()) || Eaten.IsFarmAnimal();
		if (Eaten.IsWorldItem())
		{
			FWorldItem& Item = static_cast<FWorldItem&>(Eaten);
			const int32 Kind = Item.Kind();
			if (Kind < FoodKinds || Kind == FruitKind)
			{
				bHeals = true;
			}
			else if (Kind == PotionKind)
			{
				const int32 Number = Item.Item();
				if (std::find(std::begin(Drinks), std::end(Drinks), Number) != std::end(Drinks))
				{
					UseItem(FUsedItem{Number, Item.Grade(), Item.Body.Motion.Position, Item.Facing(), this, &Item});
				}
				for (const FTakenState& Taken : TakenStates)
				{
					if (Taken.Item == Number)
					{
						FHitRecord Unstruck;
						AddStatus(Taken.Status, 100.0f, 100.0f, 100.0f, Unstruck);
					}
				}
			}
		}
		if (bHeals)
		{
			Heal(static_cast<int32>(static_cast<float>(MostHitPoints()) * HealShare), true, false);
		}
		Eaten.EndTask();
	}

	bool FBelial::HoldStep(uint32 Level)
	{
		// What it holds it spews out: its pose, then across or down (a draw), dust spewed after the body (its belly
		// holding enough), the body thrown off.
		constexpr uint32 MouthBox = 0x10;
		ObjectFlags[2] |= Object2::HoldsUnseen;
		ObjectFlags[0] |= Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x30);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, static_cast<uint16>(Random.Next() % 100u < 50u ? 1 : 2));
			}
			return false;
		case 1:
		case 2:
		{
			const bool bDown = Sequence.Steps()[Level] == 2;
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(bDown ? 0x32 : 0x31);
			}
			if (BoxCorner(MouthBox, 0).has_value())
			{
				return false;
			}
			const std::array<float, 2> Launch = DownKinds::Launch(Parameters, bDown ? 4 : 5);
			const float Spread = bDown ? 30.0f : 15.0f;
			const int32 Most = static_cast<int32>(Parameters.Float(Parameter::HoldSpewDust));
			if (Most <= DustEaten && 0 < Most)
			{
				for (int32 Count = 1;; ++Count)
				{
					std::array<float, 2> Way = Launch;
					const float Turn = Combat::RandomBetween(Random, -Spread, Spread);
					Simulation::TurnPoint(GameQuarterSine(), Turn * 0.017453292f, Way[0], Way[1]);
					const std::array<float, 2> From = HeldObject != nullptr ? HeldObject->DamageCentre()
						: Body.Motion.Position;
					if (DustEaten < 1)
					{
						break;
					}
					--DustEaten;
					if (LaunchShot(BelialShot::Dust, From, Way) == nullptr || Most <= Count)
					{
						break;
					}
				}
			}
			const float Rate = bDown ? 1.0f : Parameters.Float(Parameter::ReleaseRate);
			ReleaseHeld(0.0f, {Rate * Launch[0], Rate * Launch[1]});
			Sequence.SetStep(Level, 3);
			return false;
		}
		case 3:
			return AnimationEnded();
		default:
			return false;
		}
	}
}
