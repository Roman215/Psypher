#include "Simulation/Enemies/Frog.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/BattleDirector.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/StageCameraShake.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** FROG.*: the common frog's (C) and the other's (N) idle, paces, tongue and slam; the leaps, the slide, the
		 * spits, its dash back, its ranges and heights. */
		namespace Parameter
		{
			constexpr std::size_t CommonIdle = 0x10B2, OtherIdle = 0x10B3;
			constexpr std::size_t CommonMove = 0x10B4, OtherMove = 0x10B5, OtherDash = 0x10B6;
			constexpr std::size_t CommonTongueStart = 0x10B7, OtherTongueStart = 0x10B8, OtherTongueSpeed = 0x10B9;
			constexpr std::size_t JumpSpeedX = 0x10BA, JumpSpeedY = 0x10BB, UpperTongueSpeed = 0x10BC;
			constexpr std::size_t TongueLeapSpeed = 0x10BD, TongueLeapRise = 0x10BE;
			constexpr std::size_t SlideSpeed = 0x10BF, SlideDeceleration = 0x10C0;
			constexpr std::size_t CommonSlamStart = 0x10C1, OtherSlamStart = 0x10C2;
			constexpr std::size_t CommonSlamSpeed = 0x10C3, OtherSlamSpeed = 0x10C4;
			constexpr std::size_t SpitStart = 0x10C5, SpitWaterGravity = 0x10C6, SpitSeedStart = 0x10C7;
			constexpr std::size_t AvoidSpeed = 0x10C8, AvoidDeceleration = 0x10C9;
			constexpr std::size_t RangeNearest = 0x10CA, RangeShort = 0x10CB, RangeMiddle = 0x10CC, RangeLong = 0x10CD;
			constexpr std::size_t FarHeight = 0x10CE, LimitHeight = 0x10CF;
		}

		/** Its attacks: the tongue, the upward tongue, the tongue's leap, the slide, the slam. */
		constexpr int32 TongueAttack = 0x1D4, UpperTongueAttack = 0x1D5, TongueLeapAttack = 0x1D6, SlideAttack = 0x1D7;
		constexpr int32 SlamAttack = 0x1D8;
		/** Its paces' gain and slowing (at once); the common frog's run. */
		constexpr float AtOnce = 100000.0f, CommonDash = 8.0f;
		/** The gravity its leaps fly under; a thrown potion's. */
		constexpr float Pull = 0.7f, PotionPull = 0.3f;
		/** The box its mouth carries; a spat potion's speed up. */
		constexpr uint32 MouthBox = 3;
		constexpr float PotionRise = -5.0f;
		/** The seeds it may spit; the potions it may spit out (the mist, the burst, the smoke, the cursing cloud). */
		constexpr int32 Seeds[] = {0xE9, 0xEA};
		constexpr int32 Potions[] = {0x179, 0x189, 0x18A, 0x183};

		/** Its animations by request: the common frog's and the other's (-1: none). */
		struct FPose
		{
			int32 Request, Common, Other;
		};
		constexpr FPose Poses[] = {
			{10000, 8, 1}, {10001, 0x3A, 0x39}, {10002, 0xE, 0x8D}, {10003, 0xD, 0x8C}, {10004, 0xF, 0x8E},
			{10005, 0x13, 0x8F}, {10012, -1, 0xE}, {10013, -1, 0xD}, {10014, -1, 0xF}, {10015, -1, 0x13},
			{10016, 0x15, 0x14}, {10017, 0x17, 0x17}, {10018, 0x18, 0x18}, {10019, 0x1C, 0x1C}, {10020, 0x1A, 0x19},
			{10021, 0x3C, 0x3B}, {10022, 0x3D, 0x3D}, {10023, 0x3E, 0x3E}, {10028, 0x3F, 0x3F}, {10029, 0x41, 0x40},
			{10031, 0x27, 0x1D}, {10032, 0x28, 0x1E}, {10033, 0x29, 0x20}, {10034, 0x2A, 0x21}, {10042, -1, 0x22},
			{10043, -1, 0x23}, {10044, -1, 0x24}, {10045, -1, 0x25}, {10046, 0x79, 0x67}, {10047, 0x7A, 0x68},
			{10048, 0x7B, 0x69}, {10050, 0x8A, 0x84}, {10051, 0x8B, 0x85}, {10052, 0x35, 0x2B}, {10053, 0x38, 0x2C},
			{10054, 0x37, 0x2E}, {10055, 0x30, 0x30}, {10056, 0x38, 0x31}, {10057, 0x37, 0x33}, {10058, 0x86, 0x80},
			{10059, 0x87, 0x81}, {10060, 0x89, 0x83}, {10061, 0x8A, 0x84}, {10062, 9, 2}, {20002, 0x15, 0x14},
			{20003, 0x17, 0x17}, {20004, 0x18, 0x18}, {20005, 0x1A, 0x19}, {20013, 0x79, 0x67}, {20014, 0x7A, 0x68},
			{20015, 0x7B, 0x69}, {20016, 0x6A, 0x6D}, {20017, 0x6B, 0x6E}, {20018, 0x6C, 0x6F}, {20019, 0x70, 0x70},
			{20020, 0x71, 0x71}, {20021, 0x72, 0x72}, {20022, 0x73, 0x58}, {20023, 0x74, 0x59}, {20024, 0x75, 0x5C},
			{20025, 0x58, 0x58}, {20026, 0x5D, 0x5D}, {20027, 0x5E, 0x5E}, {20028, 0x5F, 0x5F}, {20029, 0x61, 0x60},
			{20030, 0x7D, 0x7D}, {20031, 0x7E, 0x7E}, {20032, 0x7F, 0x7F},
		};
	}

	FFrog::FFrog(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FFrog::MapAnimation(int32 Request)
	{
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return Common() ? Pose.Common : Pose.Other;
			}
		}
		return -1;
	}

	int32 FFrog::ChoosePart(int32 StageLevel) const
	{
		return StageLevel < 2 ? 1 : (StageLevel < 3 ? 2 : 0);
	}

	std::array<float, 4> FFrog::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FFrog::WalkSpeeds() const
	{
		return {Parameters.Float(Common() ? Parameter::CommonMove : Parameter::OtherMove), AtOnce, AtOnce};
	}

	FMoveSpeeds FFrog::RunSpeeds() const
	{
		return {Common() ? CommonDash : Parameters.Float(Parameter::OtherDash), AtOnce, AtOnce};
	}

	float FFrog::RunFrom() const
	{
		return Parameters.Float(Parameter::RangeMiddle);
	}

	int32 FFrog::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return static_cast<int32>(Parameters.Float(Common() ? Parameter::CommonIdle : Parameter::OtherIdle));
	}

	std::array<float, 2> FFrog::DashSpeed() const
	{
		return {Parameters.Float(Parameter::AvoidSpeed), 0.0f};
	}

	std::array<float, 2> FFrog::DashSlowing() const
	{
		return {Parameters.Float(Parameter::AvoidDeceleration), 0.0f};
	}

	int32 FFrog::RepelledReaction() const
	{
		// Repelled in its tongue's attacks it flinches; in any other, it is knocked down.
		return static_cast<uint16>(Action() - FrogAction::Tongue) <= 2 ? ObjectAction::Flinch : ObjectAction::Down;
	}

	void FFrog::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != FrogShot::Water)
		{
			return;
		}
		// The common effects' splashes, each one of two drawn, falling under its spit's gravity.
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) + 0x61;
		Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x63;
		Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) + 0x65;
		Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) + 0x65;
		Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) + 0x65;
		Look.Gravity = Parameters.Float(Parameter::SpitWaterGravity);
	}

	void FFrog::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		// Standing for a cursed body, it takes the body's statuses and mark.
		if (StandsFor == nullptr)
		{
			return;
		}
		for (const int32 Status : {StatusNumber::Burn, StatusNumber::Poison, StatusNumber::Stun, StatusNumber::Freeze})
		{
			StandsFor->GiveStatus(*this, Status);
		}
		StandsFor->GiveEffect(*this, EffectKind::VelvetMark);
	}

	void FFrog::AfterHit(FHitRecord& Hit)
	{
		// Standing for a cursed body, it passes every hit on to the body, and goes once the body has none left.
		if (StandsFor != nullptr)
		{
			FHitRecord Passed = Hit;
			StandsFor->TakeHitPassedOn(Passed);
			if (StandsFor != nullptr && StandsFor->HitPoints == 0)
			{
				EndTask();
				return;
			}
		}
		FRefinedEnemy::AfterHit(Hit);
	}

	void FFrog::TaskEnding()
	{
		// Gone, it leaves the change's smoke, and whatever held it holds the body instead.
		if (StandsFor == nullptr)
		{
			return;
		}
		RaiseChangeSmoke();
		GiveHolderTo(*StandsFor);
	}

	void FFrog::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		if (StandsFor == &Gone)
		{
			StandsFor = nullptr;
		}
	}

	void FFrog::ClassBeforeStep()
	{
		// Standing for a cursed body, it is never felled itself.
		constexpr uint32 Spared = 1u << 20;
		if (StandsFor != nullptr)
		{
			ObjectFlags[0] |= Spared;
		}
		// The giant toad shakes the ground as it leaves it and as it lands.
		if (Variant != GiantToad || Objects == nullptr)
		{
			return;
		}
		const bool bGrounded = Grounded(), bWas = Body.Ground.PreviouslyGrounded;
		if (!bGrounded && bWas)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
		}
		if (bGrounded && !bWas)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
		}
	}

	int32 FFrog::ChooseCommon(const FTargetMeasure& Of, uint16 Ended)
	{
		using namespace FrogAction;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		// Straight after a dash back it slams; behind, it turns.
		if (Ended == ObjectAction::Dash)
		{
			return QuickSlam;
		}
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		// Each draw of its own picks an action that joins the choices.
		const auto Draw = [this](std::initializer_list<std::array<int32, 2>> Table)
		{
			Combat::FWeightedChoices Sub;
			for (const auto& [Action, Weight] : Table)
			{
				Sub.Add(Action, Weight);
			}
			return Sub.Pick(Random);
		};
		Combat::FWeightedChoices Choices;
		if (Of.Gap < Short && Of.Height < Far)
		{
			// Close and level: a dash back (by its part), then its tongue or a hop.
			if (Part == 0)
			{
				Choices.Add(ObjectAction::Dash, 0x7FFF);
			}
			else if (Part != 1)
			{
				Choices.Add(ObjectAction::Dash, 0x3333);
			}
			Choices.Add(Draw({{{Tongue, 0xCCCC}}, {{ObjectAction::Jump, 0x3333}}}), 0x4CCC);
		}
		if (std::min(Middle, Long) <= Of.Gap && Of.Gap <= std::max(Middle, Long) && Of.Height < Far)
		{
			// Between its middle and long ranges and level: its spits (the potion while the battle spares one).
			Choices.Add(SpitWater, 0x4CCC);
			Choices.Add(SpitSeed, 0x4CCC);
			if (Objects != nullptr && Objects->Battle().ItemSlotFree(Settings().Difficulty))
			{
				Choices.Add(SpitPotion, 0x4CCC);
			}
		}
		if (Of.Gap < Long)
		{
			if (Far <= Of.Height)
			{
				Choices.Add(Limit <= Of.Height ? Draw({{{ObjectAction::Walk, 0xB332}}, {{ObjectAction::Jump, 0x4CCC}}})
					: Draw({{{ObjectAction::Walk, 0x6666}}, {{Slam, 0x9999}}}), 0x4CCC);
			}
			else
			{
				Choices.Add(Draw({{{Slam, 0xB332}}, {{ObjectAction::Walk, 0x4CCC}}}), 0x4CCC);
			}
		}
		Choices.Add(ObjectAction::Jump, 0x1999);
		return Choices.Pick(Random);
	}

	int32 FFrog::ChooseOther(const FTargetMeasure& Of)
	{
		using namespace FrogAction;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		Combat::FWeightedChoices Choices;
		if (Of.bBehind)
		{
			// Close and below its limit behind it, it may dash back; else it turns.
			if (!(Of.Gap < Short && Of.Height < Limit))
			{
				return ObjectAction::Turn;
			}
			Choices.Add(ObjectAction::Turn, 0x9999);
			Choices.Add(ObjectAction::Dash, 0x6666);
			return Choices.Pick(Random);
		}
		if (Short <= Of.Gap)
		{
			if (Long <= Of.Gap)
			{
				return ObjectAction::Walk;
			}
			if (Far <= Of.Height)
			{
				if (Limit <= Of.Height)
				{
					return ObjectAction::Walk;
				}
				Choices.Add(TongueLeap, 0x7FFF);
				Choices.Add(Slam, 0x4CCC);
				Choices.Add(EnemyAction::Hop, 0x3333);
			}
			else
			{
				Choices.Add(ObjectAction::Walk, 0xB332);
				Choices.Add(Slam, 0x4CCC);
			}
		}
		else if (Far <= Of.Height)
		{
			if (Limit <= Of.Height)
			{
				Choices.Add(ObjectAction::Guard, 0x6666);
				Choices.Add(ObjectAction::Dash, 0x9999);
			}
			else
			{
				Choices.Add(UpperTongue, 0x7FFF);
				Choices.Add(ObjectAction::Guard, 0x3333);
				Choices.Add(ObjectAction::Dash, 0x4CCC);
			}
		}
		else
		{
			Choices.Add(Tongue, 0x7FFF);
			Choices.Add(UpperTongue, 0x4CCC);
			Choices.Add(Slide, 0x1999);
			Choices.Add(ObjectAction::Dash, 0x1999);
		}
		return Choices.Pick(Random);
	}

	bool FFrog::ChooseAttacking()
	{
		using namespace FrogAction;
		// It chooses only on the ground.
		if (Target == nullptr || !Target->CanBeTargeted() || !Grounded())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Common() ? ChooseCommon(Measure, Action()) : ChooseOther(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
			// From within its short range it backs off to between its middle and long ranges; else it walks right up.
			return OrderWalk(Measure.Gap <= Short ? Combat::RandomBetween(Random, Middle, Long) : 0.0f, *Target, false);
		case ObjectAction::Jump:
			// A hop toward its target.
			return OrderJump({Parameters.Float(Parameter::JumpSpeedX) * FacingX, -Parameters.Float(Parameter::JumpSpeedY)});
		case TongueLeap:
		case Slam:
		case QuickSlam:
		{
			// Onto its target's centre ahead between its short and long ranges and not above its limit; else ahead by
			// its middle range, its far height up.
			const auto& Own = Body.Motion.Position;
			if (!Measure.bBehind && std::min(Short, Long) <= Measure.Gap && Measure.Gap <= std::max(Short, Long)
				&& Measure.Height <= Limit)
			{
				Point = Measure.Centre;
			}
			else
			{
				Point = {Middle * FacingX + Own[0], Own[1] - Far};
			}
			break;
		}
		case SpitWater:
		case SpitSeed:
		{
			// At its target's place, a seed drawn.
			Point = Measure.Place;
			Combat::FWeightedChoices Items;
			Items.Add(Seeds[0], 0x7FFF);
			Items.Add(Seeds[1], 0x7FFF);
			SpatItem = Items.Pick(Random);
			break;
		}
		case SpitPotion:
		{
			// At its target's place, a potion drawn, and the battle's item slot taken for it.
			Point = Measure.Place;
			Combat::FWeightedChoices Items;
			for (const int32 Potion : Potions)
			{
				Items.Add(Potion, 0x3333);
			}
			SpatItem = Items.Pick(Random);
			if (Objects != nullptr)
			{
				Objects->Battle().TakeItemSlot(*this, SpitPotion, Settings().Difficulty);
			}
			break;
		}
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FFrog::ClassAction(uint16 Number)
	{
		using namespace FrogAction;
		constexpr uint32 Level = 1;
		const bool bCommon = Common();
		const int32 TongueWait = static_cast<int32>(Parameters.Float(bCommon ? Parameter::CommonTongueStart
			: Parameter::OtherTongueStart));
		const auto SlamSpeed = [this, bCommon]
		{
			return LeapSpeedTo(Parameters.Float(bCommon ? Parameter::CommonSlamSpeed : Parameter::OtherSlamSpeed), Pull,
				Body.Motion.Position, Point);
		};
		bool bDone = false;
		switch (Number)
		{
		case Tongue:
			// The common frog's tongue is turned back by a guard.
			if (bCommon)
			{
				ObjectFlags[0] |= Object::Repellable;
			}
			AttackId = TongueAttack;
			bDone = AttackSequence(1.0f, bCommon ? 0.0f : Parameters.Float(Parameter::OtherTongueSpeed), 0.5f, Level,
				MapAnimation(20013), MapAnimation(20014), MapAnimation(20015), TongueWait, -1, false);
			break;
		case UpperTongue:
			if (bCommon)
			{
				ObjectFlags[0] |= Object::Repellable;
			}
			AttackId = UpperTongueAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::UpperTongueSpeed), 0.5f, Level, MapAnimation(20016),
				MapAnimation(20017), MapAnimation(20018), TongueWait, -1, false);
			break;
		case TongueLeap:
		{
			AttackId = TongueLeapAttack;
			const std::array<float, 2> Speed = LeapSpeedTo(Parameters.Float(Parameter::TongueLeapSpeed), Pull,
				Body.Motion.Position, Point);
			bDone = JumpAttack(Parameters.Float(Parameter::TongueLeapRise), Level, MapAnimation(10016),
				MapAnimation(10017), MapAnimation(20019), MapAnimation(20020), MapAnimation(20021), MapAnimation(10019),
				MapAnimation(10020), Speed, false);
			break;
		}
		case Slide:
			AttackId = SlideAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::SlideSpeed),
				Parameters.Float(Parameter::SlideDeceleration), Level, MapAnimation(20022), MapAnimation(20023),
				MapAnimation(20024), -1, -1, false);
			break;
		case Slam:
		{
			const uint32 Wait = static_cast<uint32>(static_cast<int32>(Parameters.Float(bCommon
				? Parameter::CommonSlamStart : Parameter::OtherSlamStart)));
			bDone = PlaySlam(Level, SlamSpeed(), Wait);
			break;
		}
		case QuickSlam:
			bDone = PlaySlam(Level, SlamSpeed(), 0);
			break;
		case SpitWater:
		case SpitSeed:
		case SpitPotion:
			Spit(Number);
			return;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FFrog::PlaySlam(uint32 Level, std::array<float, 2> Speed, uint32 Frames)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Crouched until its pose comes round.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MapAnimation(20025));
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Frames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// The slam: turned back by a guard.
			ObjectFlags[0] |= Object::Repellable;
			return RollSwing(Pull, Level + 1, MapAnimation(20026), MapAnimation(20027), MapAnimation(20028),
				MapAnimation(20029), Speed, SlamAttack, SlamAttack, SlamAttack, false);
		default:
			return false;
		}
	}

	void FFrog::Spit(uint16 Number)
	{
		using namespace FrogAction;
		constexpr uint32 Level = 1;
		const int32 Wait = static_cast<int32>(Parameters.Float(Number == SpitWater ? Parameter::SpitStart
			: Parameter::SpitSeedStart));
		if (AttackSequence(1.0f, 0.0f, 0.5f, Level, MapAnimation(20030), MapAnimation(20031), MapAnimation(20032), Wait, -1,
				false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Mouth = BoxCorner(MouthBox, 0);
		if (!Mouth)
		{
			return;
		}
		if (Number == SpitWater)
		{
			// Lobbed onto its point at its kind's pace, ahead of it.
			const FShotRecord* Record = FindShot(FrogShot::Water);
			const float Pace = Record != nullptr ? Record->Speed() : 10.0f;
			std::array<float, 2> Way = LeapSpeedTo(Pace, Parameters.Float(Parameter::SpitWaterGravity), *Mouth, Point);
			Way[0] = std::fabs(Way[0]) * FacingX;
			if (FRefinedShot* Water = LaunchShot(FrogShot::Water, *Mouth, Way, 0))
			{
				const float Speed = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
				Water->SetSpeeds(Speed, 0.0f, Speed);
			}
			return;
		}
		// Its item made at its mouth, let go of, and then used where it is (a seed planted) or thrown ahead.
		FWorldItem* Made = Objects != nullptr ? Objects->MakeHeldItem(SpatItem) : nullptr;
		if (Made == nullptr)
		{
			return;
		}
		Made->Body.Motion.Position = *Mouth;
		Made->User = this;
		Made->SetHeld(false);
		Made->LetGo();
		if (Number == SpitSeed)
		{
			UseItem(FUsedItem{Made->Item(), Made->Grade(), Made->Body.Motion.Position, Made->Facing(), this, Made});
			return;
		}
		std::array<float, 2> Speed = ItemThrowSpeed(SpatItem);
		Speed = {std::fabs(Speed[0]) * FacingX, PotionRise};
		Made->FaceWay(Speed[0] < 0.0f ? -1.0f : 1.0f);
		Made->Group = Group;
		Made->Throw(Made->Body.Motion.Position, Speed, PotionPull);
	}
}
