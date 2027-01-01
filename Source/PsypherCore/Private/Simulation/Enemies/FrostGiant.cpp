#include "Simulation/Enemies/FrostGiant.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Elemental.h"
#include "Simulation/Enemies/Troll.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0x10E0;
			constexpr std::size_t MoveSpeed = 0x10E1, MoveGain = 0x10E2, MoveSlowing = 0x10E3;
			constexpr std::size_t DashSpeed = 0x10E4, DashGain = 0x10E5, DashSlowing = 0x10E6;
			constexpr std::size_t SmashHalf = 0x10E7, SmashInterval = 0x10E8, SmashApart = 0x10E9, SmashStep = 0x10EA,
				SmashShrink = 0x10EB;
			constexpr std::size_t BodyPressStart = 0x10EC, BodyPressSpeed = 0x10ED, BodyPressLeast = 0x10EE;
			constexpr std::size_t HipPressStart = 0x10EF, HipPressBounds = 0x10F0, HipPressSpeed = 0x10F1,
				HipPressWait = 0x10F2, HipPressBoundWait = 0x10F3;
			constexpr std::size_t WaveHalf = 0x10F4, WaveInterval = 0x10F5, WaveApart = 0x10F6, WaveStep = 0x10F7;
			constexpr std::size_t ElementalInterval = 0x10F8;
			constexpr std::size_t StormStart = 0x10F9, StormFrames = 0x10FA, StormPower = 0x10FB;
			constexpr std::size_t FootHalf = 0x10FC, FootInterval = 0x10FD, FootApart = 0x10FE, FootStep = 0x10FF,
				FootShrink = 0x1100;
			constexpr std::size_t PunchStay = 0x1101, PunchEffectScale = 0x1102, PunchFront = 0x1103, PunchBack = 0x1104,
				PunchInterval = 0x1105, PunchApart = 0x1106, PunchStep = 0x1107, PunchScale = 0x1108,
				PunchShrink = 0x1109, RockCount = 0x110A, RockScale = 0x110B;
			constexpr std::size_t RollMost = 0x110D, RollSpeed = 0x110E, RollGain = 0x110F, RollRise = 0x1111,
				RollGravity = 0x1112;
			constexpr std::size_t FrostInterval = 0x1113;
			constexpr std::size_t RangeNearest = 0x1114, RangeShort = 0x1115, RangeMiddle = 0x1116, RangeLong = 0x1117;
			constexpr std::size_t PinchWait = 0x111B, StormWait = 0x111C;
		}

		/** Its zones, facing right: before it, which its storm sweeps; about its fist, where its punch's rocks fall. */
		constexpr std::array<float, 4> Zones[] = {{70.0f, -400.0f, 1100.0f, 0.0f}, {-40.0f, -200.0f, 80.0f, -100.0f}};
		/** Its fist: the box its blows land at and its shots leave from. */
		constexpr uint32 FistBox = 3;
		/** Its back: the boxes its cages hang at (the first three) and its nose's frost at (the fourth). */
		constexpr uint32 BackBox = 5;
		constexpr uint32 FrostPlace = 3;
		/** Its second sprite: the tracks of its front, drawn above its cages. */
		constexpr int32 FrontSprite = 4;
		constexpr std::size_t FrontFirstTrack = 4;
		/** The gravity its leaps fall by. */
		const float LeapPull = std::bit_cast<float>(0x3F333333u);
		/** The poses its cage plays. */
		constexpr int32 CageRattle = 0x72, CageIdle = 0x73, CageTucked = 0x74, CageDropStart = 0x75, CageDropping = 0x76;
		/** The actions its cages lie still in (by the action asked of the giant) and its frost goes in. */
		bool TucksCages(uint16 Next)
		{
			if (Next < 103)
			{
				return Next <= 29 && ((0x3E008000u >> Next) & 1u) != 0;
			}
			return static_cast<uint32>(Next - 103) <= 8 && ((0x103u >> (Next - 103)) & 1u) != 0;
		}
		bool EndsFrost(uint16 Next)
		{
			return (Next <= 29 && ((0x3E069800u >> Next) & 1u) != 0) || Next == FrostGiantAction::DashRoll;
		}
	}

	FFrostGiant::FFrostGiant(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// Its body and its front (three sprites more it never plays).
		SetSpriteCount(5);
		FrostWait = FrostWaitGiven = static_cast<int32>(Parameters.Float(Parameter::FrostInterval));
		Cages.reserve(3);
		// Its body is part of the stage: what stands on it is carried.
		bSuppliesStageCollision = true;
		// The factory's set-up: the enemy's height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	FFrostGiantCage* FFrostGiant::Cage(int32 Index) const
	{
		return 0 <= Index && static_cast<std::size_t>(Index) < Cages.size() ? Cages[static_cast<std::size_t>(Index)]
			: nullptr;
	}

	void FFrostGiant::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		for (FFrostGiantCage*& Kept : Cages)
		{
			if (static_cast<const FRefinedObject*>(Kept) == &Gone)
			{
				Kept = nullptr;
			}
		}
		if (static_cast<const FRefinedObject*>(Frost) == &Gone)
		{
			Frost = nullptr;
		}
	}

	int32 FFrostGiant::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return 3;
		case 10001: return 0x27;
		case 10002: return 0xC;
		case 10003: return 0xB;
		case 10004: return 0xD;
		case 10005: return 0xE;
		case 10007: return 0x10;
		case 10008: return 0xF;
		case 10009: return 0x11;
		case 10010: return 0x12;
		case 10016: return 0x13;
		case 10017: return 0x14;
		case 10018: return 0x15;
		case 10019: return 0x18;
		case 10020: return 0x16;
		case 10030: return 0x25;
		case 10031: return 6;
		case 10032: return 7;
		case 10033: return 8;
		case 10034: return 9;
		case 10050:
		case 10061: return 0x2D;
		case 10058: return 0x22;
		case 10059: return 0x23;
		case 10060: return 0x24;
		case 10062: return 2;
		case 10063: return 5;
		case 20002: return 0x19;
		case 20003: return 0x1A;
		case 20004: return 0x1B;
		case 20005: return 0x1C;
		case 20006: return 0x1D;
		case 20007: return 0x1E;
		case 20008: return 0x1F;
		case 20009: return 0x20;
		default: return -1;
		}
	}

	void FFrostGiant::AnimationSet()
	{
		// Its front plays what its body plays (only on a change).
		Simulation::FSprite& Front = *SpriteAt(FrontSprite);
		if (Front.Animation != BodySprite.Animation)
		{
			SetRefinedSpritePose(Front, BodySprite.Animation, 0.0f, &ExtraEvents[FrontSprite - 1]);
		}
	}

	void FFrostGiant::SyncSprites()
	{
		// The three it never plays keep their own place; its front takes all, drawn two above its body in its layer.
		for (int32 Index = 1; Index < FrontSprite; ++Index)
		{
			CopySpriteState(*SpriteAt(Index), BodySprite, SpritePart::All & ~SpritePart::Place);
		}
		Simulation::FSprite& Front = *SpriteAt(FrontSprite);
		CopySpriteState(Front, BodySprite, SpritePart::All);
		Front.Depth = RankSortKey(CurrentDrawRank()) + 2;
	}

	void FFrostGiant::DressShot(int32 Kind, FShotLook& Look)
	{
		const auto Common = [this, &Look](int32 Flying)
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = Flying;
		};
		const auto Own = [this, &Look](int32 Flying, int32 Striking, int32 Hitting, int32 Spent, int32 Landing)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = Flying;
			Look.Poses[4] = Striking;
			Look.Poses[5] = Hitting;
			Look.Poses[6] = Spent;
			Look.Poses[7] = Landing;
		};
		switch (Kind)
		{
		case FrostGiantShot::LandWave:
			Common(static_cast<int32>(Random.Next() & 1u) + 0x2D);
			return;
		case FrostGiantShot::LandWaves:
			Common(static_cast<int32>(Random.Next() & 1u) + 0x37);
			return;
		case FrostGiantShot::Splash:
		case FrostGiantShot::Splashes:
			Own(0x59, -1, -1, -1, -1);
			return;
		case FrostGiantShot::IceBall:
			Own(0x5D, 0x5F, 0x5F, 0x5F, 0x5E);
			return;
		case FrostGiantShot::Rock:
		{
			// One of two rocks by a draw: its flight and its landing.
			const int32 Which = static_cast<int32>((Random.Next() * 2u) & 2u);
			Own(Which + 0x67, -1, -1, -1, Which | 0x68);
			return;
		}
		case FrostGiantShot::NoseFrost:
			Own(0x61, -1, -1, -1, -1);
			return;
		case FrostGiantShot::Icicle:
			Own(0x7D, 0x7E, -1, 0x7E, 0x7E);
			return;
		case FrostGiantShot::Unused:
			Own(0x7F, -1, -1, -1, -1);
			return;
		default:
			return;
		}
	}

	std::array<float, 4> FFrostGiant::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FFrostGiant::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	FMoveSpeeds FFrostGiant::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashGain),
			Parameters.Float(Parameter::DashSlowing)};
	}

	const std::array<float, 4>* FFrostGiant::Zone(int32 Index) const
	{
		return 0 <= Index && Index < 2 ? &Zones[Index] : nullptr;
	}

	int32 FFrostGiant::IdleChoiceFrames(uint16) const
	{
		// While its nose's frost hangs, it chooses again at once.
		return Frost != nullptr ? 1 : static_cast<int32>(Parameters.Float(Parameter::IdleFrames));
	}

	void FFrostGiant::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		// Its three cages, made where it stands, facing its way, each hung at its place on its back.
		if (Objects == nullptr)
		{
			return;
		}
		for (int32 Place = 0; Place < 3; ++Place)
		{
			// The factory makes its cage's class for its type and that variant.
			FFrostGiantCage* Hung = static_cast<FFrostGiantCage*>(
				Objects->MakeActor(Type, CageVariant, *this, Body.Motion.Position, FacingX));
			if (Hung != nullptr)
			{
				Hung->HangOn(*this, Place);
			}
			Cages.push_back(Hung);
		}
	}

	void FFrostGiant::ClassBeforeStep()
	{
		bCarrying = false;
		ObjectFlags[0] |= Object::NearFallStart;
		// While the player lies down, gets up or is felled, what stands on it is not carried.
		if (const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr; Player != nullptr)
		{
			const uint16 Hers = Player->Action();
			if (Hers == ObjectAction::Down || Hers == ObjectAction::GetUp || Hers == ObjectAction::Death)
			{
				ObjectFlags[1] |= 1u << 24;
			}
		}
		ObjectFlags[0] |= Object::NoPush;
		if (0 < FrostWait)
		{
			--FrostWait;
		}
	}

	void FFrostGiant::AfterStep()
	{
		// Its front shows its tracks from the fifth on.
		Simulation::FSprite& Front = *SpriteAt(FrontSprite);
		for (std::size_t Index = 0; Index < Front.Tracks.size(); ++Index)
		{
			if (Index < FrontFirstTrack)
			{
				Front.Tracks[Index].Flags |= Simulation::SpriteTrackFlags::Hidden;
			}
			else
			{
				Front.Tracks[Index].Flags &= ~Simulation::SpriteTrackFlags::Hidden;
			}
		}
		if (Action() == ObjectAction::Entrance)
		{
			return;
		}
		// Its cages drawn behind its body, the last of them before it.
		for (std::size_t Place = 0; Place < Cages.size(); ++Place)
		{
			if (Cages[Place] != nullptr)
			{
				Cages[Place]->SortOffset = Place + 1 < Cages.size() ? -1 : 1;
			}
		}
		// Its cages kept at their places on its back, and its frost before its nose (gone without a place for it).
		for (std::size_t Place = 0; Place < Cages.size(); ++Place)
		{
			FFrostGiantCage* Hung = Cages[Place];
			if (Hung == nullptr || Hung->Action() == ObjectAction::Down || Hung->Action() == ObjectAction::Death)
			{
				continue;
			}
			if (const std::optional<std::array<float, 2>> At = BoxCorner(BackBox, 0, static_cast<uint32>(Place)))
			{
				Hung->Body.Motion.Position = *At;
			}
		}
		if (Frost != nullptr)
		{
			if (const std::optional<std::array<float, 2>> At = BoxCorner(BackBox, 0, FrostPlace))
			{
				Frost->Body.Motion.Position = *At;
			}
			else
			{
				Frost->Vanish();
			}
		}
	}

	void FFrostGiant::ActionChanging(uint16 Next)
	{
		if (Frost != nullptr && EndsFrost(Next))
		{
			Frost->Vanish();
		}
		const bool bTuck = TucksCages(Next);
		for (FFrostGiantCage* Hung : Cages)
		{
			if (Hung == nullptr)
			{
				continue;
			}
			if (bTuck)
			{
				Hung->Tuck();
			}
			else
			{
				Hung->Untuck();
			}
		}
	}

	bool FFrostGiant::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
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
			// Within its short range it walks to its middle one; within its middle range to its short one; else up to it.
			float Distance = Bounds[2];
			if (Bounds[1] < Of.Gap)
			{
				Distance = Of.Gap < Bounds[2] ? Bounds[1] : 0.0f;
			}
			return OrderWalk(Distance, *Engaged, false);
		}
		case FrostGiantAction::BodyPress:
		case FrostGiantAction::HipPress:
			Point = Of.Place;
			break;
		case FrostGiantAction::Rush:
			// Past its target by its middle range, or short of it by its short range; beyond its long range, its middle
			// range on its way.
			Point = Of.Place;
			if (Of.Gap <= Bounds[1])
			{
				Point[0] = Of.Place[0] + Bounds[2] * Of.Side;
			}
			else if (Of.Gap <= Bounds[3])
			{
				Point[0] = Of.Place[0] - Bounds[1] * Of.Side;
			}
			else
			{
				Point[0] = Bounds[2] * FacingX + Body.Motion.Position[0];
			}
			break;
		case FrostGiantAction::IceBall:
			Point = Of.Centre;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FFrostGiant::Choose(const FTargetMeasure& Of)
	{
		using namespace FrostGiantAction;
		constexpr int32 Walk = ObjectAction::Walk, Turn = ObjectAction::Turn;
		const auto Bounds = Ranges();
		if (Of.bBehind)
		{
			if (Of.Gap < Bounds[0])
			{
				const int32 Choices[] = {Turn, Pinch, Swing, FootPressBehind};
				const int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0x11997);
			}
			if (Of.Gap < Bounds[1])
			{
				const int32 Choices[] = {Turn, FootPressBehind, Swing, HipPress};
				const int32 Weights[] = {0x7FFF, 0x4CCC, 0x1999, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
			}
			if (Of.Gap < Bounds[2])
			{
				const int32 Choices[] = {Turn, FootPressBehind, HipPress};
				const int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			return Turn;
		}
		// Its nose's frost, when none hangs, its wait is out and its target stands within its short range.
		if (Frost == nullptr && FrostWait == 0 && Of.Gap < Bounds[1])
		{
			return NoseFrost;
		}
		if (Of.Gap < Bounds[0])
		{
			const int32 Choices[] = {Smash, Pinch, Swing, SuperPunch, FootPress, IceBreath, Walk};
			const int32 Weights[] = {0x6666, 0x4CCC, 0x3333, 0x1999, 0x1999, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0x14CC9);
		}
		if (Of.Gap < Bounds[1])
		{
			const int32 Choices[] = {Smash, FootPress, SuperPunch, Rush, IceBreath, FreezeStorm};
			const int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333, 0x1999, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0x14CC9);
		}
		if (Of.Gap < Bounds[2])
		{
			const int32 Choices[] = {IceBall, HipPress, Rush, IceBreath, FreezeStorm};
			const int32 Weights[] = {0x6666, 0x4CCC, 0x3333, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0x11997);
		}
		if (Of.Gap < Bounds[3])
		{
			const int32 Choices[] = {IceBall, BodyPress, Rush, IceBreath, FreezeStorm};
			const int32 Weights[] = {0x6666, 0x4CCC, 0x4CCC, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0x13330);
		}
		const int32 Choices[] = {Walk, Rush};
		const int32 Weights[] = {0x9999, 0x6666};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
	}

	void FFrostGiant::ClassAction(uint16 Number)
	{
		using namespace FrostGiantAction;
		switch (Number)
		{
		case Pinch:
			AttackId = 0x1DB;
			if (PinchSteps(1))
			{
				EndAction(0);
			}
			return;
		case Smash:
			AttackId = 0x1DC;
			if (SmashSteps(1, 0))
			{
				EndAction(0);
			}
			return;
		case Swing:
			AttackId = 0x1DD;
			if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x3A, 0x3B, 0x3C, 0, -1, false))
			{
				EndAction(0);
			}
			return;
		case BodyPress:
			bCarrying = true;
			ObjectFlags[1] |= 1u << 25;
			if (BodyPressSteps(1, static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::BodyPressStart)))))
			{
				EndAction(0);
			}
			return;
		case HipPress:
			bCarrying = true;
			ObjectFlags[1] |= 1u << 25;
			if (HipPressSteps(1, static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::HipPressStart))),
				static_cast<int32>(Parameters.Float(Parameter::HipPressBounds))))
			{
				EndAction(0);
			}
			return;
		case IceBreath:
			IceBreathStep();
			return;
		case FreezeStorm:
			AttackId = 0x1E4;
			if (FreezeStormSteps(1, static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::StormStart))),
				static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::StormFrames)))))
			{
				EndAction(0);
			}
			return;
		case FootPress:
		case FootPressBehind:
			AttackId = Number == FootPress ? 0x1E5 : 0x1E6;
			if (FootPressSteps(1, Number == FootPressBehind))
			{
				EndAction(0);
			}
			return;
		case SuperPunch:
			SuperPunchStep();
			return;
		case Rush:
			bCarrying = true;
			if (RushSteps(1))
			{
				EndAction(0);
			}
			return;
		case DashRoll:
			bCarrying = true;
			ObjectFlags[1] |= 1u << 25;
			if (DashRollSteps(1))
			{
				EndAction(0);
			}
			return;
		case IceBall:
			IceBallStep();
			return;
		case NoseFrost:
			NoseFrostStep();
			return;
		default:
			return;
		}
	}

	void FFrostGiant::AimAtTarget(bool bAheadOnly)
	{
		// Its point at its target the nearer way round, when within its long range (and ahead, when asked).
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return;
		}
		const float TheirX = Engaged->Body.Motion.Position[0];
		if (bAheadOnly && !LiesAhead(TheirX))
		{
			return;
		}
		if (DistanceAcrossTo(TheirX) <= Ranges()[3])
		{
			Point = {NearerX(Body.Motion.Position[0], TheirX), Engaged->Body.Motion.Position[1]};
		}
	}

	bool FFrostGiant::PinchSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its frost goes as it reaches out.
			if (Sequence.OnEntry(Level, true) && Frost != nullptr)
			{
				Frost->Vanish();
			}
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x30, 0x31, -1,
				static_cast<int32>(Parameters.Float(Parameter::PinchWait)), -1, false))
			{
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 1);
				}
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (PlayToEnd(Level + 1, 0x32))
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			return PlayToEnd(Level + 1, 0x33);
		default:
			return false;
		}
	}

	void FFrostGiant::SplashAtFist(int32 Count, int32 Interval, float Across, float Step, float Shrink, int32 Shake)
	{
		const std::optional<std::array<float, 2>> Fist = BoxCorner(FistBox, 0);
		if (!Fist)
		{
			return;
		}
		if (0 <= Shake && Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, Shake);
		}
		// The one at its fist is held to its punch's step from it (as every blow's is).
		LaunchGroundShot(FrostGiantShot::Splash, *Fist, {FacingX, 0.0f}, 0, 1.0f, (*Fist)[1],
			Parameters.Float(Parameter::PunchStep));
		LaunchGroundRow(FrostGiantShot::Splashes, *Fist, Across, Step, 1.0f, -Shrink, Count, 0, Interval, 1);
		LaunchGroundRow(FrostGiantShot::Splashes, *Fist, -Across, Step, 1.0f, -Shrink, Count, 0, Interval, 1);
	}

	bool FFrostGiant::SmashSteps(uint32 Level, int32 WindUpFrames)
	{
		if (ShotPointPosed())
		{
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
			}
			SplashAtFist(static_cast<int32>(Parameters.Float(Parameter::SmashHalf)),
				static_cast<int32>(Parameters.Float(Parameter::SmashInterval)), Parameters.Float(Parameter::SmashApart),
				Parameters.Float(Parameter::SmashStep), Parameters.Float(Parameter::SmashShrink), -1);
		}
		return AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x35, 0x36, 0x37, WindUpFrames, -1, false);
	}

	bool FFrostGiant::FootPressSteps(uint32 Level, bool bBehind)
	{
		if (ShotPointPosed())
		{
			SplashAtFist(static_cast<int32>(Parameters.Float(Parameter::FootHalf)),
				static_cast<int32>(Parameters.Float(Parameter::FootInterval)), Parameters.Float(Parameter::FootApart),
				Parameters.Float(Parameter::FootStep), Parameters.Float(Parameter::FootShrink), 2);
		}
		const int32 Pose = bBehind ? 3 : 0;
		return AttackSequence(1.0f, 0.0f, 0.5f, Level, Pose + 0x53, Pose + 0x54, Pose + 0x55, -1, -1, false);
	}

	bool FFrostGiant::BodyPressSteps(uint32 Level, uint32 StartFrames)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x3E);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (StartFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
		{
			if (Sequence.OnEntry(Level, true))
			{
				AimAtTarget(true);
			}
			// Leapt to its point in its frames at its pace, never fewer than its least.
			const int32 Frames = std::max(static_cast<int32>(DistanceAcrossTo(Point[0])
				/ Parameters.Float(Parameter::BodyPressSpeed)), static_cast<int32>(Parameters.Float(Parameter::BodyPressLeast)));
			const std::array<float, 2> Speed = LeapSpeedInFrames(LeapPull, Body.Motion.Position, Point,
				static_cast<uint32>(Frames));
			return RollSwing(LeapPull, Level + 1, 0x3F, 0x40, 0x41, 0x42, Speed, 0x1DE, 0x1DF, 0x1E0, false);
		}
		default:
			return false;
		}
	}

	bool FFrostGiant::HipPressSteps(uint32 Level, uint32 StartFrames, int32 Bounds)
	{
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 0)
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x44);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		if (Step == 1)
		{
			if (StartFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		}
		// Its drop (step 2) and each bound after it.
		const bool bFirst = Step == 2;
		const bool bLast = Bounds <= static_cast<int32>(Step) - 2;
		if (Sequence.OnEntry(Level, true))
		{
			AimAtTarget(false);
			// A bound landing close to its point lands beside it instead, short of it by a draw within its ranges.
			if (!bFirst && DistanceAcrossTo(Point[0]) < Ranges()[0])
			{
				const float Way = SideOf(Body.Motion.Position[0], Point[0]);
				Point = Body.Motion.Position;
				Point[0] = Combat::RandomBetween(Random, Ranges()[0], Ranges()[1]) * Way + Point[0];
				Point[0] = NearerX(Body.Motion.Position[0], Point[0]);
			}
		}
		const float Wait = Parameters.Float(bFirst ? Parameter::HipPressWait : Parameter::HipPressBoundWait);
		if (DropAttack(Parameters.Float(Parameter::HipPressSpeed), Level + 1, bFirst ? 0x45 : -1, bFirst ? 0x46 : 0x49,
			0x47, bLast ? 0x4A : 0x48, Point, 0x1E1, 0x1E2, static_cast<uint32>(static_cast<int32>(Wait)), -1))
		{
			if (bLast)
			{
				return true;
			}
			Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
		}
		// Its landing's waves: one where it lands, rows either way.
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Fist = BoxCorner(FistBox, 0))
			{
				LaunchGroundShot(FrostGiantShot::LandWave, *Fist, {FacingX, 0.0f}, 0, 1.0f, 100000.0f, 320.0f);
				const int32 Count = static_cast<int32>(Parameters.Float(Parameter::WaveHalf));
				const int32 Interval = static_cast<int32>(Parameters.Float(Parameter::WaveInterval));
				const float Apart = Parameters.Float(Parameter::WaveApart);
				const float WaveStep = Parameters.Float(Parameter::WaveStep);
				LaunchGroundRow(FrostGiantShot::LandWaves, *Fist, Apart, WaveStep, 1.0f, 0.0f, Count, 0, Interval, 1);
				LaunchGroundRow(FrostGiantShot::LandWaves, *Fist, -Apart, WaveStep, 1.0f, 0.0f, Count, 0, Interval, 1);
			}
		}
		return false;
	}

	void FFrostGiant::IceBreathStep()
	{
		AttackId = 0x1E3;
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x4C, 0x4D, 0x4E, -1, -1, false))
		{
			EndAction(0);
		}
		// An ice elemental from its mouth every so often, its way drawn from below it to above it.
		const uint32 Interval = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::ElementalInterval)));
		if (Sequence.Ages()[0] % Interval != 0)
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(FistBox, 0))
		{
			const float Rise = Combat::RandomBetween(Random, -1.0f, std::bit_cast<float>(0x3F19999Au));
			if (Objects != nullptr)
			{
				// The factory makes the elemental's class for its type.
				if (FRefinedEnemy* Made = Objects->Summon(FElemental::Type, ElementalVariant, *this, *Mouth, FacingX))
				{
					static_cast<FElemental*>(Made)->SetFacingHeight(Rise);
				}
			}
		}
	}

	bool FFrostGiant::FreezeStormSteps(uint32 Level, uint32 StartFrames, uint32 StormFrames)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x4F);
			}
			if (BodySprite.MainTrackTurnedBack()
				&& static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::StormWait))) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (StartFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (PlayToEnd(Level + 1, 0x50))
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x51);
			}
			// The bodies before it driven its way.
			if (Objects != nullptr)
			{
				FForceZone Storm;
				Storm.Kind = FForceZone::EKind::AlongWay;
				Storm.Point = {FacingX, 0.0f};
				Storm.Power = Parameters.Float(Parameter::StormPower);
				const std::optional<FStrikeBox> Area = PlacedZone(0);
				Storm.Area = Area ? *Area : FStrikeBox{};
				Storm.Owner = this;
				Objects->AddForceZone(Storm);
			}
			if (StormFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		}
		case 4:
			return PlayToEnd(Level + 1, 0x52);
		default:
			return false;
		}
	}

	void FFrostGiant::SuperPunchStep()
	{
		AttackId = 0x1E7;
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 99, 100, 0x65, -1,
			static_cast<int32>(Parameters.Float(Parameter::PunchStay)), false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Fist = BoxCorner(FistBox, 0);
		if (!Fist)
		{
			return;
		}
		const float Step = Parameters.Float(Parameter::PunchStep);
		const float Scale = Parameters.Float(Parameter::PunchScale);
		const float Shrink = Parameters.Float(Parameter::PunchShrink);
		const int32 Interval = static_cast<int32>(Parameters.Float(Parameter::PunchInterval));
		const float Apart = Parameters.Float(Parameter::PunchApart);
		LaunchGroundShot(FrostGiantShot::Splash, *Fist, {FacingX, 0.0f}, 0, Scale + 0.1f, (*Fist)[1], Step);
		// Its row ahead stands at a depth drawn for it; the shorter row behind at none.
		const float Depth = Combat::RandomBetween(Random, -10.0f, 10.0f);
		std::vector<FRefinedShot*> Ahead;
		LaunchGroundRow(FrostGiantShot::Splashes, *Fist, Apart * FacingX, Step, Scale, -Shrink,
			static_cast<int32>(Parameters.Float(Parameter::PunchFront)), 0, Interval, 1, &Ahead);
		for (FRefinedShot* Splash : Ahead)
		{
			Splash->SetDepth(Depth);
		}
		LaunchGroundRow(FrostGiantShot::Splashes, *Fist, -(Apart * FacingX), Step, Scale, -Shrink,
			static_cast<int32>(Parameters.Float(Parameter::PunchBack)), 0, Interval, 1);
		// Rocks shaken down within its zone about its fist, each heading down and away from it.
		if (const std::optional<FStrikeBox> Zone = PlacedZone(1); Zone && !Zone->Empty())
		{
			for (int32 Rock = 0; Rock < static_cast<int32>(Parameters.Float(Parameter::RockCount)); ++Rock)
			{
				const std::array<float, 2> From = PointIn(*Zone);
				std::array<float, 2> Way{Combat::RandomBetween(Random, 0.0f, std::bit_cast<float>(0x3E99999Au)), -1.0f};
				if (From[0] < (*Fist)[0])
				{
					Way[0] = -Way[0];
				}
				const int32 Delay = Combat::RandomInt(Random, 0, 5) + 10;
				if (FRefinedShot* Fallen = LaunchShot(FrostGiantShot::Rock, From, Way, Delay))
				{
					const float Size = Parameters.Float(Parameter::RockScale);
					Fallen->Rescale({Size, Size});
					Fallen->SetStartSpeed(Combat::RandomBetween(Random, Fallen->Speeds()[0], Fallen->Speeds()[1]));
				}
			}
		}
		// Its blow's burst, at its fist, its way.
		if (FStageEffect* Burst = RaiseOwnEffect(0x66))
		{
			Burst->Place = *Fist;
			Burst->Direction = {FacingX, 0.0f};
			const float Size = Parameters.Float(Parameter::PunchEffectScale);
			Burst->Scale = {Size, Size};
		}
	}

	bool FFrostGiant::RushSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			AttackId = 0x1E8;
			const float Slowing = Parameters.Float(Parameter::DashSlowing);
			if (!Charge(Parameters.Float(Parameter::DashSpeed), 0.0f, 0.0f, Slowing, 1.0f, Level + 1, 0x6B, 0x6C, -1,
				Point, -1, -1, -1, false, false))
			{
				return false;
			}
			// Its target still ahead and beyond its short range: it rolls on.
			if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0])
				&& Ranges()[1] <= DistanceAcrossTo(Engaged->Body.Motion.Position[0]))
			{
				Request(FrostGiantAction::DashRoll);
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		}
		case 1:
			Drag = 0.0f;
			EaseSpeeds(Parameters.Float(Parameter::DashSlowing));
			AttackId = 0x1E8;
			if (PlayToEnd(Level + 1, 0x6D))
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FFrostGiant::DashRollSteps(uint32 Level)
	{
		Drag = 0.0f;
		constexpr uint32 RollEvent = 32;
		constexpr int32 RollSound = 560117;
		const float Slowing = Parameters.Float(Parameter::DashSlowing);
		const float Speed = Parameters.Float(Parameter::RollSpeed);
		const float Gain = Parameters.Float(Parameter::RollGain);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6E);
			}
			EaseSpeeds(Slowing, 3.0f);
			AttackId = 0x1E8;
			if ((BodyEvents.Flags & RollEvent) != 0)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = FacingX * 3.0f + VelocityX;
			}
			ObjectFlags[0] |= Object::OwnMotion;
			GainSpeeds(Gain, Speed);
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6F);
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::RollRise);
				PlaySound(RollSound);
			}
			Gravity = Parameters.Float(Parameter::RollGravity);
			ObjectFlags[0] |= Object::OwnMotion;
			GainSpeeds(Gain, Speed);
			AttackId = 0x1E9;
			// It bounds again as it lands, shaking the view.
			if (0.0f <= Body.Ground.VerticalVelocity && Grounded())
			{
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::RollRise);
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 2);
				}
				PlaySound(RollSound);
			}
			// It rolls its longest: the shorter end the original meant to allow, at a wall or off its target, is never
			// reached, as its least is never read.
			if (static_cast<int32>(Parameters.Float(Parameter::RollMost)) < static_cast<int32>(Sequence.Ages()[Level]))
			{
				Sequence.SetStep(Level, 3);
				return false;
			}
			Body.Motion.ContactFlags &= ~(1u << 25);
			return false;
		}
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x70);
			}
			ObjectFlags[0] |= Object::OwnMotion;
			EaseSpeeds(Slowing, 3.0f);
			if ((BodyEvents.Flags & RollEvent) != 0)
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FFrostGiant::IceBallStep()
	{
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x5A, 0x5B, 0x5C, -1, -1, false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Fist = BoxCorner(FistBox, 0);
		if (!Fist)
		{
			return;
		}
		// At its target's centre when that stands ahead between its short and long ranges; else its point.
		Engaged = ThinkTarget();
		if (Engaged != nullptr && Engaged->CanBeTargeted())
		{
			const float Across = DistanceAcrossTo(Engaged->Body.Motion.Position[0]);
			if (LiesAhead(Engaged->Body.Motion.Position[0]))
			{
				const float Short = Parameters.Float(Parameter::RangeShort), Long = Parameters.Float(Parameter::RangeLong);
				if (Long <= Short ? (Across <= Short && Long <= Across) : (Short <= Across && Across <= Long))
				{
					Point = Engaged->DamageCentre();
				}
			}
		}
		const FShotRecord* Record = FindShot(FrostGiantShot::IceBall);
		const float Pace = Record != nullptr ? Record->Speed() : 10.0f;
		const std::array<float, 2> Way = LeapSpeedTo(Pace, LeapPull, *Fist, Point);
		if (FRefinedShot* Ball = LaunchShot(FrostGiantShot::IceBall, *Fist, Way, 0))
		{
			const float Speed = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
			Ball->SetTopSpeed(Speed);
			Ball->SetStartSpeed(Speed);
		}
	}

	void FFrostGiant::NoseFrostStep()
	{
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, -1, 0x60, -1, -1, -1, false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Fist = BoxCorner(FistBox, 0);
		if (!Fist)
		{
			return;
		}
		if (Frost != nullptr)
		{
			Frost->EndTask();
		}
		Frost = LaunchShot(FrostGiantShot::NoseFrost, *Fist, {FacingX, 0.0f});
		// Its next frost waits its interval and an ice ball's flight (the ice ball's kind is read for it).
		const FShotRecord* Record = FindShot(FrostGiantShot::IceBall);
		const int32 Flight = Record != nullptr ? Record->Frames() : 600;
		FrostWait = FrostWaitGiven = static_cast<int32>(Parameters.Float(Parameter::FrostInterval)) + Flight;
	}

	FFrostGiantCage::FFrostGiantCage(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		ReadyWait = static_cast<uint32>(Combat::RandomInt(Random, 0, 0x3D));
		IdleWait = static_cast<uint32>(Combat::RandomInt(Random, 0x3C, 0xB5));
		// The factory's set-up: the enemy's height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FFrostGiantCage::HangOn(FFrostGiant& Giant, int32 Place)
	{
		Bearer = &Giant;
		BackPlace = Place;
	}

	void FFrostGiantCage::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		if (static_cast<const FRefinedObject*>(Bearer) == &Gone)
		{
			Bearer = nullptr;
		}
	}

	void FFrostGiantCage::Tuck()
	{
		if (Action() != ObjectAction::Death && Action() != Tucked)
		{
			Request(Tucked);
		}
	}

	void FFrostGiantCage::Untuck()
	{
		if (Action() == Tucked)
		{
			Request(ObjectAction::Readied);
		}
	}

	int32 FFrostGiantCage::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000:
		case 10001: return CageIdle;
		case 10021: return 0x79;
		case 10022: return 0x7A;
		case 10023: return 0x7B;
		case 10030: return 0x25;
		case 10063: return CageRattle;
		default: return -1;
		}
	}

	void FFrostGiantCage::EndAction(int32)
	{
		// It never chooses: back to its idle.
		Request(ObjectAction::Idle);
	}

	void FFrostGiantCage::OnDeath()
	{
		// Struck open, its troll is thrown out where it hung, facing a way drawn for it, up and down through its giant.
		const float Facing = Combat::RandomBetween(Random, -1.0f, 1.0f);
		if (Objects != nullptr && Bearer != nullptr)
		{
			if (FRefinedEnemy* Troll = Objects->MakeActor(FTroll::Type, 0, *Bearer, Body.Motion.Position, Facing))
			{
				Troll->ThrowIn({0.0f, -10.0f}, true);
			}
		}
		EndTask();
	}

	void FFrostGiantCage::FollowGiant()
	{
		// Its sprite takes its giant's mirroring, colours, view, layer and sort; its draw places, scales and turns it
		// by its own.
		if (Bearer != nullptr)
		{
			CopySpriteState(BodySprite, Bearer->Sprite(), SpritePart::All & ~(SpritePart::Place | SpritePart::Scale));
			DrawLayer = Bearer->DrawLayer;
			DrawRank = Bearer->CurrentDrawRank();
		}
	}

	void FFrostGiantCage::RunActions()
	{
		// The enemy's own before and after its step; its step its own: kept on its giant's back, it never thinks.
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Before)
			{
				AttackId = -1;
				ClassFrameFlags();
				return true;
			}
			if (Phase == ESequencePhase::After)
			{
				Hover();
				ClassAfterSequence();
				return true;
			}
			const uint16 Number = Action();
			// Gone with its giant.
			if (Bearer == nullptr)
			{
				EndTask();
			}
			ObjectFlags[1] |= (1u << 0) | (1u << 1) | (1u << 2) | (1u << 8) | (1u << 9) | (1u << 11) | (1u << 14)
				| (1u << 19) | (1u << 21);
			ObjectFlags[0] |= (1u << 21) | (1u << 23);
			if (HitPoints != 0)
			{
				ObjectFlags[1] |= 1u << 3;
			}
			if (Number != ObjectAction::Down && Number != ObjectAction::Death)
			{
				Gravity = 0.0f;
				Drag = 0.0f;
				ObjectFlags[0] |= (1u << 24) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 7)
					| (1u << 8) | (1u << 9) | (1u << 10) | (1u << 11) | (1u << 12);
				ObjectFlags[1] |= 1u << 20;
				ObjectFlags[2] |= 1u << 10;
			}
			switch (Number)
			{
			case ObjectAction::Entrance:
			{
				constexpr uint32 RunsThroughPauseFlag = 1u << 6;
				ObjectFlags[1] |= RunsThroughPauseFlag;
				if (Sequence.Steps()[1] == 0)
				{
					Sequence.SetStep(1, 1);
					break;
				}
				Request(ComeIn());
				Appear();
				break;
			}
			case ObjectAction::Readied:
				ReadiedSteps();
				break;
			case ObjectAction::Idle:
				IdleSteps();
				break;
			case ObjectAction::Death:
				// Gone from sight, and over.
				if (Sequence.OnEntry(0, true))
				{
					SetAnimation(-1);
				}
				EndTask();
				break;
			case Drop:
				DropSteps();
				break;
			case Tucked:
				if (Sequence.OnEntry(0, true))
				{
					SetAnimation(CageTucked);
				}
				break;
			case ObjectAction::Flinch:
				FlinchAction();
				break;
			case ObjectAction::Down:
				DownAction();
				break;
			case ObjectAction::GroundSlide:
				GroundSlideAction();
				break;
			case ObjectAction::GetUp:
				GetUpAction();
				break;
			case ObjectAction::Stunned:
				StunnedAction();
				break;
			case ObjectAction::Frozen:
				FrozenAction();
				break;
			default:
				break;
			}
			FollowGiant();
			return true;
		});
	}

	void FFrostGiantCage::ReadiedSteps()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (ReadyWait < Sequence.Ages()[0])
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(CageRattle);
			}
			if (AnimationEnded())
			{
				Request(ObjectAction::Idle);
			}
			return;
		default:
			return;
		}
	}

	void FFrostGiantCage::IdleSteps()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(CageIdle);
		}
		if (IdleWait < Sequence.Ages()[0])
		{
			Request(Drop);
		}
	}

	void FFrostGiantCage::DropSteps()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(CageDropStart);
			}
			if (AnimationEnded() || BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
		{
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(CageDropping);
			}
			// Its icicle, loosed by its giant from its box, heading down and a little aside by a draw.
			const std::optional<std::array<float, 2>> Hand = BoxCorner(FistBox, 0);
			if (Hand && Bearer != nullptr)
			{
				const std::array<float, 2> Way{Combat::RandomBetween(Random, std::bit_cast<float>(0xBE99999Au),
					std::bit_cast<float>(0x3E99999Au)), -1.0f};
				Bearer->LooseIcicle(*Hand, Way);
				Sequence.SetStep(1, 2);
			}
			return;
		}
		case 2:
			if (AnimationEnded())
			{
				Request(ObjectAction::Idle);
			}
			return;
		default:
			return;
		}
	}
}
