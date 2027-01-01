#include "Simulation/Enemies/Alraune.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/DownKinds.h"
#include "Simulation/Enemies/Grizzly.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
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
			constexpr std::size_t IdleFrames = 0xA1B, ChildIdleFrames = 0xA1C, PlantIdleFrames = 0xA1D;
			constexpr std::size_t AppearWaitLeast = 0xA1E, AppearWaitMost = 0xA1F;
			constexpr std::size_t Scale = 0xA20, ChildScale = 0xA21;
			/** Each of the alraune's, the child's and the mandragora's, in that order (the mandragora has no dash). */
			constexpr std::size_t MoveSpeed = 0xA22, MoveGain = 0xA25, MoveSlowing = 0xA28;
			constexpr std::size_t DashSpeed = 0xA2B, DashGain = 0xA2D, DashSlowing = 0xA2F;
			constexpr std::size_t SporeShare = 0xA31, SporeWait = 0xA32, SporeGravity = 0xA33, SporeFrames = 0xA34,
				SporeInterval = 0xA35, SporeCount = 0xA36;
			constexpr std::size_t HeartShare = 0xA37, HeartWait = 0xA38, HeartHomingWait = 0xA39, HeartHomingTurn = 0xA3A,
				HeartFrames = 0xA3B;
			constexpr std::size_t SeedGunFrames = 0xA3C, SeedGunRate = 0xA3D;
			constexpr std::size_t MandragoraShare = 0xA3E, MandragoraSeedCount = 0xA3F, MandragoraLeast = 0xA40,
				MandragoraWait = 0xA41;
			constexpr std::size_t BulbMost = 0xA42, ChildMost = 0xA43, BulbMostHard = 0xA44, ChildMostHard = 0xA45;
			constexpr std::size_t GrizzlyShare = 0xA46, GrizzlyMost = 0xA47, GrizzlyMostHard = 0xA48,
				GrizzlyWait = 0xA49;
			constexpr std::size_t EatWait = 0xA4A, EatRate = 0xA4B, EatenToGrow = 0xA4C;
			constexpr std::size_t GrowFrames = 0xA4D, GrownFrames = 0xA4E;
			/** Each of the three's, in that order. */
			constexpr std::size_t RangeShort = 0xA4F, RangeMiddle = 0xA52, RangeLong = 0xA55;
			constexpr std::size_t FarHeight = 0xA58;
		}

		/** The nearest range every class of the three keeps (the common enemy's). */
		constexpr float RangeNearest = 50.0f;
		/** Its zones, facing right: before it at its height; before it above that; about its mouth, where spores rise. */
		constexpr std::array<float, 4> Zones[] = {{0.0f, -360.0f, 500.0f, -220.0f}, {0.0f, -600.0f, 500.0f, -320.0f},
			{-45.0f, -460.0f, 80.0f, -300.0f}};
		/** Its mouth: the box its shots leave from. */
		constexpr uint32 MouthBox = 3;
		/** The mandragora's bite holds its grizzly until this box of its eating pose is gone. */
		constexpr uint32 EatBox = 16;
		/** The poses its down drops a seed in. */
		constexpr int32 FirstDroppingPose = 0x45, LastDroppingPose = 0x47;
		/** Its share of hit points that counts as none. */
		const float NoShare = std::bit_cast<float>(0x34000000u);
		/** Its fans' headings, low to high, each fan's in turn. */
		const float FanWays[3][3] = {{std::bit_cast<float>(0x3E4CCCCCu), 0.7f, 1.2f}, {-0.5f, 0.0f, 0.5f},
			{-0.7f, -0.2f, 0.3f}};

		/** The plants' limits on the hard difficulties, else the others. */
		int32 Most(const FRefinedParameters& Parameters, const FCombatSettings& Settings, std::size_t Normal,
			std::size_t Hard)
		{
			return static_cast<int32>(Parameters.Float(EDifficulty::Hard <= Settings.Difficulty ? Hard : Normal));
		}
	}

	FAlrauneBase::FAlrauneBase(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		// The factory's set-up: the enemy's height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FAlrauneBase::MapAnimation(int32 Request)
	{
		const int32 Playing = BodySprite.Animation;
		switch (Request)
		{
		case 10000: return 0x2F;
		case 10001: return 0x40;
		case 10002: return 0x32;
		case 10003: return 0x31;
		case 10004: return 0x33;
		case 10005: return 0x34;
		case 10006: return 0x35;
		case 10007: return 0x37;
		case 10008: return 0x36;
		case 10009: return 0x38;
		case 10010: return 0x39;
		case 10021:
		{
			// Its down: without hit points its last; the child's own; the alraune's two by turns, the second at no share.
			if (HitPoints == 0)
			{
				return 0x46;
			}
			if (ObjectType != FAlraune::Type)
			{
				return 0x50;
			}
			return NoShare <= std::fabs(HitPointShare()) && bFirstDownPose ? 0x45 : 0x4F;
		}
		case 10028: return static_cast<uint32>(Playing - 0x45) < 2u ? -1 : 0x51;
		case 10029: return (Playing | 2) == 0x47 ? static_cast<int32>(Seed & 1u) | 0x48 : 0x52;
		case 10030:
			if (Playing == 0x4F)
			{
				return 0x51;
			}
			return ObjectType == FAlraune::Type ? -1 : 0x46;
		case 10031: return 0x3A;
		case 10032: return 0x3B;
		case 10033: return 0x3C;
		case 10034: return 0x3D;
		case 10046: return 0x55;
		case 10047: return 0x56;
		case 10048: return 0x58;
		case 10050: return 0x3E;
		case 10051: return 0x3F;
		case 10058: return 0x4A;
		case 10059: return 0x4B;
		case 10060: return 0x4C;
		case 10061: return 0x3E;
		case 10062: return 0x30;
		case 10063: return 0x2E;
		default: return -1;
		}
	}

	const std::array<float, 4>* FAlrauneBase::Zone(int32 Index) const
	{
		return 0 <= Index && Index < static_cast<int32>(std::size(Zones)) ? &Zones[Index] : nullptr;
	}

	void FAlrauneBase::DressShot(int32 Kind, FShotLook& Look)
	{
		const auto Own = [this, &Look](int32 Flying, int32 Striking, int32 Spent, int32 Landing)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = Flying;
			Look.Poses[4] = Striking;
			Look.Poses[6] = Spent;
			Look.Poses[7] = Landing;
		};
		switch (Kind)
		{
		case AlrauneShot::Seed:
		case AlrauneShot::GunSeed:
			Own(0x74, 0x75, 0x75, 0x75);
			return;
		case AlrauneShot::MandragoraSeed:
			Own(0x77, 0x75, 0x75, 0x76);
			return;
		case AlrauneShot::Spore:
			Own(0x86, -1, -1, 0x87);
			Look.Gravity = Parameters.Float(Parameter::SporeGravity);
			return;
		case AlrauneShot::Heart:
		case AlrauneShot::CharmingHeart:
			// In the common effects, homing on its target after a while.
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = 0xA2;
			Look.Poses[4] = 0xA3;
			Look.Poses[6] = 0xA3;
			Look.Poses[7] = 0xA3;
			Look.Homing.Target = Engaged;
			Look.Homing.Wait = static_cast<int32>(Parameters.Float(Parameter::HeartHomingWait));
			Look.Homing.Turn = Parameters.Float(Parameter::HeartHomingTurn);
			return;
		case AlrauneShot::Dropped:
			Own(0x42, -1, -1, 0x43);
			return;
		default:
			return;
		}
	}

	bool FAlrauneBase::DownPhases(uint32 Level)
	{
		ObjectFlags[0] |= Object::Walking;
		if (FloatingDown(Level, MapAnimation(10021), false))
		{
			// Its next down takes the other pose (the first again at no share).
			bFirstDownPose = std::fabs(HitPointShare()) < NoShare || !bFirstDownPose;
			return true;
		}
		DropSeed(true);
		return false;
	}

	bool FAlrauneBase::DeathSequence(uint32 Level)
	{
		if (FRefinedEnemy::DeathSequence(Level))
		{
			return true;
		}
		DropSeed(false);
		return false;
	}

	void FAlrauneBase::DropSeed(bool bOnce)
	{
		// In its down's poses: once each as its mouth is placed, or (dying) each time its mouth is newly posed.
		const int32 Playing = BodySprite.Animation;
		if (Playing < FirstDroppingPose || LastDroppingPose < Playing)
		{
			return;
		}
		if (bOnce ? bSeedDropped : !ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Mouth = BoxCorner(MouthBox, 0);
		if (!Mouth)
		{
			return;
		}
		if (bOnce)
		{
			bSeedDropped = true;
		}
		LaunchAtMouth(AlrauneShot::Dropped, {-FacingX, -1.0f}, true);
	}

	void FAlrauneBase::LaunchAtMouth(int32 Kind, std::array<float, 2> Direction, bool bDrawSpeed, int32 Delay)
	{
		const std::optional<std::array<float, 2>> Mouth = BoxCorner(MouthBox, 0);
		if (!Mouth)
		{
			return;
		}
		FRefinedShot* Shot = LaunchShot(Kind, *Mouth, Direction, Delay);
		if (Shot != nullptr && bDrawSpeed)
		{
			Shot->SetStartSpeed(Combat::RandomBetween(Random, Shot->Speeds()[0], Shot->Speeds()[1]));
		}
	}

	bool FAlrauneBase::SharedAction(uint16 Number)
	{
		using namespace AlrauneAction;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case Swipe:
		{
			AttackId = 0;
			switch (Sequence.Steps()[Level])
			{
			case 0:
				// Its reach first, then a swipe at its target's height: before it, above that, else low.
				if (PlayToEnd(Level + 1, 0x55))
				{
					const uint16 Reach = TargetInZone(Engaged, 0) ? 2 : (TargetInZone(Engaged, 1) ? 3 : 1);
					Sequence.SetStep(Level, Reach);
				}
				return true;
			case 1:
				bDone = AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, -1, 0x56, 0x58, -1, -1, false);
				break;
			case 2:
				bDone = AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, -1, 0x5B, 0x5D, -1, -1, false);
				break;
			case 3:
				bDone = AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, -1, 0x60, 0x62, -1, -1, false);
				break;
			default:
				break;
			}
			break;
		}
		case Lash:
		{
			AttackId = 1;
			constexpr uint32 Least = 90;
			switch (Sequence.Steps()[Level])
			{
			case 0:
				if (Sequence.OnEntry(Level, true))
				{
					SetAnimation(0x79);
				}
				if (AnimationEnded())
				{
					Sequence.SetStep(Level, 1);
				}
				break;
			case 1:
				// Held out until its window of events 5-6 holds, past its least frames.
				if (Sequence.OnEntry(Level, true))
				{
					SetAnimation(0x7A);
				}
				ObjectFlags[0] |= Object::NoPush;
				if (Least < Sequence.Ages()[Level] && InEventWindow(5, 6))
				{
					Sequence.SetStep(Level, 2);
				}
				break;
			case 2:
				if (Sequence.OnEntry(Level, true))
				{
					SetAnimation(0x7B);
				}
				bDone = AnimationEnded();
				break;
			default:
				break;
			}
			break;
		}
		case Rush:
			AttackId = 1;
			bDone = RushSteps(Level, RushPoint);
			break;
		default:
			return false;
		}
		if (bDone)
		{
			EndAction(0);
		}
		return true;
	}

	bool FAlrauneBase::RushSteps(uint32 Level, std::array<float, 2> To)
	{
		bool bSlowing = true;
		const uint16 Step = Sequence.Steps()[Level];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7E);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7F);
			}
			ObjectFlags[0] |= Object::NoPush;
			// On until a wall or its point.
			bSlowing = false;
			constexpr uint32 Walls = Contact::WallLeft | Contact::WallRight;
			if ((Body.Motion.ContactFlags & Walls) != 0 || WithinReach(To))
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		}
		case 2:
			ObjectFlags[0] |= Object::NoPush;
			if (std::fabs(VelocityX) < 0.1f)
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
				SetAnimation(0x80);
			}
			if (AnimationEnded())
			{
				return true;
			}
			break;
		default:
			break;
		}
		SteerToward(To, RunSpeeds(), false, bSlowing);
		return false;
	}

	FAlraune::FAlraune(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FAlrauneBase(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		SporeWait = static_cast<int32>(Parameters.Float(Parameter::SporeWait));
		HeartWait = static_cast<int32>(Parameters.Float(Parameter::HeartWait));
		MandragoraWait = static_cast<int32>(Parameters.Float(Parameter::MandragoraWait));
		GrizzlyWait = static_cast<int32>(Parameters.Float(Parameter::GrizzlyWait));
	}

	std::array<float, 4> FAlraune::Ranges() const
	{
		return {RangeNearest, Parameters.Float(Parameter::RangeShort), Parameters.Float(Parameter::RangeMiddle),
			Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FAlraune::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	FMoveSpeeds FAlraune::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashGain),
			Parameters.Float(Parameter::DashSlowing)};
	}

	int32 FAlraune::IdleChoiceFrames(uint16) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleFrames));
	}

	void FAlraune::ClassSetUp()
	{
		FAlrauneBase::ClassSetUp();
		const float Size = Parameters.Float(Parameter::Scale);
		DrawScale = {Size, Size};
	}

	void FAlraune::EntryPoseAction()
	{
		ObjectFlags[1] |= Object1::Weightless | 1u;
		FAlrauneBase::EntryPoseAction();
	}

	void FAlraune::ClassBeforeStep()
	{
		using namespace AlrauneAction;
		const uint16 Number = Action();
		if (0 < MandragoraWait)
		{
			--MandragoraWait;
		}
		// Its spores' wait runs but while it rains them, its hearts' but while it looses them.
		if (Number != Spores && 0 < SporeWait)
		{
			--SporeWait;
		}
		if (Number != Hearts && 0 < HeartWait)
		{
			--HeartWait;
		}
		CallGrizzlies();
	}

	bool FAlraune::MayCallGrizzlies() const
	{
		if (HitPoints == 0 || Parameters.Float(Parameter::GrizzlyShare) < HitPointShare() || Objects == nullptr)
		{
			return false;
		}
		const FCombatSettings& Options = Settings();
		return static_cast<uint32>(Objects->Count(FGrizzly::Type, 0))
				< static_cast<uint32>(Most(Parameters, Options, Parameter::GrizzlyMost, Parameter::GrizzlyMostHard))
			&& static_cast<uint32>(Objects->Count(FAlrauneBulb::Type, 0))
				< static_cast<uint32>(Most(Parameters, Options, Parameter::BulbMost, Parameter::BulbMostHard))
			&& static_cast<uint32>(Objects->Count(FAlrauneChild::Type, 0))
				< static_cast<uint32>(Most(Parameters, Options, Parameter::ChildMost, Parameter::ChildMostHard));
	}

	void FAlraune::CallGrizzlies()
	{
		if (!MayCallGrizzlies())
		{
			return;
		}
		if (0 < GrizzlyWait)
		{
			--GrizzlyWait;
		}
		if (GrizzlyWait != 0)
		{
			return;
		}
		// From beyond a side of the view drawn, by its long range and a little, at its own height, heading in.
		const float Reach = Ranges()[3];
		const float Side = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
		const float CameraX = Objects->Camera().Pose().X;
		const float Spread = Combat::RandomBetween(Random, -60.0f, 60.0f);
		const std::array<float, 2> Place{CameraX - Side * (Spread + Reach), Body.Motion.Position[1]};
		Objects->Summon(FGrizzly::Type, 0, *this, Place, Side);
		GrizzlyWait = static_cast<int32>(Parameters.Float(Parameter::GrizzlyWait));
	}

	bool FAlraune::MaySowMandragoras() const
	{
		if (Parameters.Float(Parameter::MandragoraShare) < HitPointShare() || MandragoraWait != 0 || Objects == nullptr)
		{
			return false;
		}
		const FCombatSettings& Options = Settings();
		return static_cast<uint32>(Objects->Count(FAlrauneMandragora::Type, 0))
				< static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::MandragoraLeast)))
			&& static_cast<uint32>(Objects->Count(FAlrauneBulb::Type, 0))
				< static_cast<uint32>(Most(Parameters, Options, Parameter::BulbMost, Parameter::BulbMostHard))
			&& static_cast<uint32>(Objects->Count(FAlrauneChild::Type, 0))
				< static_cast<uint32>(Most(Parameters, Options, Parameter::ChildMost, Parameter::ChildMostHard));
	}

	bool FAlraune::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		const int32 Chosen = Choose(Of);
		const auto Bounds = Ranges();
		if (Chosen == AlrauneAction::Rush)
		{
			RushPoint = {Of.Ground[0] + Bounds[3] * Of.Side, Of.Ground[1]};
		}
		else if (Chosen == ObjectAction::Walk)
		{
			const float Distance = Combat::RandomBetween(Random, Bounds[2], Bounds[3]);
			return OrderWalk(Of.Gap <= Bounds[2] ? Distance : 0.0f, *Engaged, false);
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FAlraune::Choose(const FTargetMeasure& Of)
	{
		using namespace AlrauneAction;
		constexpr int32 Walk = ObjectAction::Walk, Turn = ObjectAction::Turn;
		const auto Bounds = Ranges();
		if (Of.bBehind)
		{
			if (Bounds[0] < Of.Gap)
			{
				return Turn;
			}
			const int32 Choices[] = {Turn, Lash};
			const int32 Weights[] = {0xCCCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (MaySowMandragoras())
		{
			return MandragoraSeeds;
		}
		if (Of.Gap <= Bounds[1])
		{
			const int32 Choices[] = {Swipe, Lash, Rush};
			const int32 Weights[] = {0x9999, 0x3333, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (Bounds[3] < Of.Gap)
		{
			return Walk;
		}
		// Weakened, spores or hearts by a draw each, their waits out.
		if (HitPointShare() <= Parameters.Float(Parameter::SporeShare) && SporeWait == 0 && Random.Next() % 100u < 30u)
		{
			return Spores;
		}
		if (HitPointShare() <= Parameters.Float(Parameter::HeartShare) && HeartWait == 0 && Random.Next() % 100u < 30u)
		{
			return Hearts;
		}
		const int32 Choices[] = {Seeds, SeedGun, Rush, Walk};
		const int32 Weights[] = {0x4CCC, 0x4CCC, 0x3333, 0x3333};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
	}

	void FAlraune::ClassAction(uint16 Number)
	{
		using namespace AlrauneAction;
		if (SharedAction(Number))
		{
			return;
		}
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case Spores:
			bDone = SporesStep();
			break;
		case Hearts:
			bDone = HeartsStep();
			break;
		case Seeds:
			bDone = SeedsSteps(Level);
			break;
		case SeedGun:
			bDone = SeedGunSteps(Level);
			break;
		case MandragoraSeeds:
			bDone = MandragoraSeedsStep();
			break;
		default:
			EndAction(0);
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FAlraune::SporesStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			SporeWait = static_cast<int32>(Parameters.Float(Parameter::SporeWait));
		}
		// Every so often, while its mouth is placed, spores at points drawn about it, each a little later.
		const uint32 Interval = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SporeInterval)));
		if (Sequence.Ages()[0] % Interval == 0 && BoxCorner(MouthBox, 0).has_value())
		{
			if (const std::optional<FStrikeBox> Area = PlacedZone(2))
			{
				for (int32 Index = 0; Index < static_cast<int32>(Parameters.Float(Parameter::SporeCount)); ++Index)
				{
					const std::array<float, 2> At = PointIn(*Area);
					FRefinedShot* Spore = LaunchShot(AlrauneShot::Spore, At, {FacingX, -0.8f}, Index * 3);
					if (Spore != nullptr)
					{
						Spore->SetStartSpeed(Combat::RandomBetween(Random, Spore->Speeds()[0], Spore->Speeds()[1]));
					}
				}
			}
		}
		return AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x83, 0x84, 0x85, -1,
			static_cast<int32>(Parameters.Float(Parameter::SporeFrames)), false);
	}

	bool FAlraune::HeartsStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			HeartWait = static_cast<int32>(Parameters.Float(Parameter::HeartWait));
		}
		if (ShotPointPosed())
		{
			// Charming hearts for Cornelius and Oswald, else plain ones.
			int32 Kind = AlrauneShot::Heart;
			if (Engaged != nullptr && Engaged->IsPlayer())
			{
				const FRefinedPlayer* Player = Engaged->AsPlayer();
				Kind = Player != nullptr && (Player->Character | 2) == 3 ? AlrauneShot::CharmingHeart : AlrauneShot::Heart;
			}
			if (BoxCorner(MouthBox, 0).has_value())
			{
				LaunchAtMouth(Kind, {FacingX, -0.5f}, false);
				LaunchAtMouth(Kind, {FacingX, 0.0f}, false);
				LaunchAtMouth(Kind, {FacingX, 0.5f}, false);
			}
		}
		return AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x89, 0x8A, 0x8B, -1,
			static_cast<int32>(Parameters.Float(Parameter::HeartFrames)), false);
	}

	bool FAlraune::SeedsSteps(uint32 Level)
	{
		// Three fans of three seeds, each loosed as its mouth is newly posed in its strike, then the next.
		const uint16 Step = Sequence.Steps()[Level];
		if (2u < Step)
		{
			return false;
		}
		if (ShotPointPosed() && BoxCorner(MouthBox, 0).has_value())
		{
			for (const float Way : FanWays[Step])
			{
				LaunchAtMouth(AlrauneShot::Seed, {FacingX, Way}, false);
			}
		}
		switch (Step)
		{
		case 0:
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x66, 0x68, -1, -1, -1, false))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x6C, 0x6D, -1, -1, -1, false))
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		default:
			return AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x71, 0x72, 0x73, -1, -1, false);
		}
	}

	bool FAlraune::SeedGunSteps(uint32 Level)
	{
		const uint16 Step = Sequence.Steps()[Level];
		const bool bStop = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SeedGunFrames)))
			< Sequence.Ages()[Level];
		switch (Step)
		{
		case 0:
		{
			// Its height by its target's: level within its long range and below half its far height, high within its
			// middle range above its far height, else low.
			uint16 Aim = 2;
			const float FarHeight = Parameters.Float(Parameter::FarHeight);
			if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0]))
			{
				const auto Gap = [this](bool bDown)
				{
					return bDown ? DistanceDown(*Engaged, true) : DistanceAcross(*Engaged, true);
				};
				const auto Bounds = Ranges();
				if (Gap(false) < Bounds[3] && Gap(true) < FarHeight * 0.5f)
				{
					Aim = 1;
				}
				else if (Gap(false) < Bounds[2])
				{
					Aim = FarHeight < Gap(true) ? 3 : 2;
				}
			}
			Sequence.SetStep(Level, Aim);
			return false;
		}
		case 1:
			return FireSeedGun(Level + 1, 0x66, 0x68, 0x69, 0.5f, 0.5f, bStop);
		case 2:
			return FireSeedGun(Level + 1, 0x6B, 0x6D, 0x6E, 0.0f, 0.1f, bStop);
		case 3:
			return FireSeedGun(Level + 1, 0x70, 0x72, 0x73, -0.2f, 0.3f, bStop);
		default:
			return false;
		}
	}

	bool FAlraune::FireSeedGun(uint32 Level, int32 Start, int32 Loop, int32 End, float Aim, float Spread, bool bStop)
	{
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 0)
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Start);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		}
		if (Step == 1)
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(End);
			}
			return AnimationEnded();
		}
		// Its gun's loop, played again and again until it is told to stop, a seed at each mouthful.
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(Loop);
		}
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(MouthBox, 0))
			{
				const float Way = Combat::RandomBetween(Random, -Spread, Spread) + Aim;
				LaunchShot(AlrauneShot::GunSeed, *Mouth, {FacingX, Way});
			}
		}
		AnimationRate = Parameters.Float(Parameter::SeedGunRate);
		if (AnimationEnded())
		{
			Sequence.SetStep(Level, bStop ? 1 : static_cast<uint16>(Step + 1));
		}
		return false;
	}

	bool FAlraune::MandragoraSeedsStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			MandragoraWait = static_cast<int32>(Parameters.Float(Parameter::MandragoraWait));
		}
		if (ShotPointPosed() && BoxCorner(MouthBox, 0).has_value())
		{
			for (int32 Index = 0; Index < static_cast<int32>(Parameters.Float(Parameter::MandragoraSeedCount)); ++Index)
			{
				LaunchAtMouth(AlrauneShot::MandragoraSeed, {FacingX, -0.2f}, true);
			}
		}
		return AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x70, 0x72, 0x73, -1, -1, false);
	}

	FAlrauneChild::FAlrauneChild(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FAlrauneBase(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
	}

	std::array<float, 4> FAlrauneChild::Ranges() const
	{
		return {RangeNearest, Parameters.Float(Parameter::RangeShort + 1), Parameters.Float(Parameter::RangeMiddle + 1),
			Parameters.Float(Parameter::RangeLong + 1)};
	}

	FMoveSpeeds FAlrauneChild::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed + 1), Parameters.Float(Parameter::MoveGain + 1),
			Parameters.Float(Parameter::MoveSlowing + 1)};
	}

	FMoveSpeeds FAlrauneChild::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed + 1), Parameters.Float(Parameter::DashGain + 1),
			Parameters.Float(Parameter::DashSlowing + 1)};
	}

	int32 FAlrauneChild::IdleChoiceFrames(uint16) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::ChildIdleFrames));
	}

	void FAlrauneChild::ClassSetUp()
	{
		FAlrauneBase::ClassSetUp();
		const float Size = Parameters.Float(Parameter::ChildScale);
		DrawScale = {Size, Size};
	}

	bool FAlrauneChild::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		const int32 Chosen = Choose(Of);
		const auto Bounds = Ranges();
		if (Chosen == AlrauneAction::Rush)
		{
			RushPoint = {Of.Ground[0] + Bounds[3] * Of.Side, Of.Ground[1]};
		}
		else if (Chosen == ObjectAction::Walk)
		{
			return OrderWalk(Combat::RandomBetween(Random, 0.0f, Bounds[1]), *Engaged, false);
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FAlrauneChild::Choose(const FTargetMeasure& Of)
	{
		using namespace AlrauneAction;
		constexpr int32 Walk = ObjectAction::Walk, Turn = ObjectAction::Turn;
		const auto Bounds = Ranges();
		if (Of.bBehind)
		{
			if (Bounds[0] < Of.Gap)
			{
				return Turn;
			}
			const int32 Choices[] = {Turn, Lash};
			const int32 Weights[] = {0xCCCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (Of.Gap <= Bounds[1])
		{
			const int32 Choices[] = {Swipe, Lash};
			const int32 Weights[] = {0xCCCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (Bounds[3] < Of.Gap)
		{
			return Walk;
		}
		const int32 Choices[] = {Walk, Rush};
		const int32 Weights[] = {0xB332, 0x4CCC};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
	}

	void FAlrauneChild::ClassAction(uint16 Number)
	{
		if (!SharedAction(Number))
		{
			EndAction(0);
		}
	}

	FAlrauneBulb::FAlrauneBulb(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		GrowWait = static_cast<int32>(Parameters.Float(Parameter::GrowFrames));
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FAlrauneBulb::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return bLarge ? 0x28 : 0x1C;
		case 10001: return bLarge ? 0x2B : 0x1F;
		case 10014: return bLarge ? 0x2C : 0x20;
		case 10050: return bLarge ? 0x29 : 0x1D;
		case 10051: return bLarge ? 0x2A : 0x1E;
		case 10061: return bLarge ? 0x29 : 0x1D;
		default: return -1;
		}
	}

	void FAlrauneBulb::ClassBeforeStep()
	{
		if (0 < GrowWait)
		{
			--GrowWait;
		}
	}

	bool FAlrauneBulb::ChooseAttacking()
	{
		if (GrowWait != 0)
		{
			return false;
		}
		if (bLarge && Objects != nullptr)
		{
			// Grown large, it waits while children and bulbs growing into them already make up the most.
			FActorQuery Growing;
			Growing.Source = this;
			Growing.Side = EQuerySide::Friendly;
			Growing.Type = Type;
			Growing.Action = Grow;
			Growing.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
				| FActorQuery::Attached | FActorQuery::Status3;
			std::vector<FRefinedObject*> Found;
			Objects->Query(Growing, &Found);
			const int32 About = Objects->Count(FAlrauneChild::Type, 0) + static_cast<int32>(Found.size());
			if (Most(Parameters, Settings(), Parameter::ChildMost, Parameter::ChildMostHard) <= About)
			{
				return false;
			}
		}
		Request(Grow);
		return true;
	}

	void FAlrauneBulb::ClassAction(uint16 Number)
	{
		if (Number != Grow)
		{
			EndAction(0);
			return;
		}
		ObjectFlags[0] |= Object::Sixteen;
		if (bLarge)
		{
			// Grown, it opens into a child where it stands.
			if (PlayToEnd(1, 0x2E))
			{
				if (Objects != nullptr)
				{
					Objects->MakeActor(FAlrauneChild::Type, 0, *this, Body.Motion.Position, FacingX);
				}
				EndTask();
			}
			return;
		}
		if (PlayToEnd(1, 0x27))
		{
			bLarge = true;
			GrowWait = static_cast<int32>(Parameters.Float(Parameter::GrownFrames));
			EndAction(0);
		}
	}

	FAlrauneMandragora::FAlrauneMandragora(const FSpriteAnimationSet& BodyAnimations,
		const FRefinedParameters& InParameters, Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		AppearWait = static_cast<uint32>(Combat::RandomInt(Random,
			static_cast<int32>(Parameters.Float(Parameter::AppearWaitLeast)),
			static_cast<int32>(Parameters.Float(Parameter::AppearWaitMost))));
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FAlrauneMandragora::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return 3;
		case 10001: return 0xB;
		case 10002: return 6;
		case 10003: return 5;
		case 10004: return 7;
		case 10005: return 8;
		case 10021: return 0xC;
		case 10022: return 0xD;
		case 10023: return 0xE;
		case 10028: return 0xF;
		case 10029: return 0x10;
		case 10050: return 9;
		case 10051: return 10;
		case 10058: return 0x11;
		case 10059: return 0x12;
		case 10060: return 0x13;
		case 10061: return 9;
		case 10062: return 4;
		case 10063: return 2;
		default: return -1;
		}
	}

	std::array<float, 4> FAlrauneMandragora::Ranges() const
	{
		return {RangeNearest, Parameters.Float(Parameter::RangeShort + 2), Parameters.Float(Parameter::RangeMiddle + 2),
			Parameters.Float(Parameter::RangeLong + 2)};
	}

	FMoveSpeeds FAlrauneMandragora::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed + 2), Parameters.Float(Parameter::MoveGain + 2),
			Parameters.Float(Parameter::MoveSlowing + 2)};
	}

	int32 FAlrauneMandragora::IdleChoiceFrames(uint16) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::PlantIdleFrames));
	}

	bool FAlrauneMandragora::Edible(const FRefinedObject& Other)
	{
		return Other.ObjectType == FGrizzly::Type && !Other.HasEffect(EffectKind::Curse);
	}

	bool FAlrauneMandragora::MayStrike(const FRefinedObject& Other) const
	{
		return !Other.Ended() && Edible(Other);
	}

	bool FAlrauneMandragora::ReadiedStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Below ground, unseen and out of play, until its wait is out.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(1);
				DrawLayer = 1;
			}
			ObjectFlags[0] |= Object::NoPush | Object::Sixteen | Object::OutOfSight;
			if (AppearWait < Sequence.Ages()[Level])
			{
				DrawLayer = LaneLayer;
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (PlayToEnd(Level + 1, MapAnimation(10063)))
			{
				EatWait = static_cast<int32>(Parameters.Float(Parameter::EatWait));
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	void FAlrauneMandragora::ClassBeforeStep()
	{
		const uint16 Number = Action();
		if (Number == ObjectAction::Readied)
		{
			ObjectFlags[2] |= Object2::Shadowless;
		}
		if (Number == ObjectAction::Walk)
		{
			ObjectFlags[0] |= Object::NoPush;
		}
		if (0 < EatWait)
		{
			--EatWait;
		}
	}

	FRefinedObject* FAlrauneMandragora::ThinkTarget()
	{
		// Its wait out and bulbs below their most, the nearest grizzly about, of whatever side.
		if (EatWait == 0 && Objects != nullptr
			&& static_cast<uint32>(Objects->Count(FAlrauneBulb::Type, 0))
				< static_cast<uint32>(Most(Parameters, Settings(), Parameter::BulbMost, Parameter::BulbMostHard)))
		{
			FActorQuery Query;
			Query.Source = this;
			Query.Side = EQuerySide::Any;
			Query.Type = FGrizzly::Type;
			Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::Attached | FActorQuery::Status3;
			if (FRefinedObject* Grizzly = Objects->Query(Query))
			{
				return Grizzly;
			}
		}
		return Target;
	}

	bool FAlrauneMandragora::ChooseAttacking()
	{
		// Eaten enough, it turns into a bulb while bulbs are below their most.
		if (static_cast<int32>(Parameters.Float(Parameter::EatenToGrow)) <= Eaten && Objects != nullptr
			&& static_cast<uint32>(Objects->Count(FAlrauneBulb::Type, 0))
				< static_cast<uint32>(Most(Parameters, Settings(), Parameter::BulbMost, Parameter::BulbMostHard)))
		{
			Request(Sprout);
			return true;
		}
		if (Engaged == nullptr || !Edible(*Engaged))
		{
			return ChooseHeldBack();
		}
		if (!Engaged->CanBeTargeted())
		{
			return false;
		}
		// Set on a grizzly: turned to it, at it within its short range, else straight up to it.
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		const int32 Chosen = Of.bBehind ? ObjectAction::Turn : (Ranges()[1] < Of.Gap ? ObjectAction::Walk : Bite);
		if (Chosen == ObjectAction::Walk)
		{
			return OrderWalk(0.0f, *Engaged, false);
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FAlrauneMandragora::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case Bite:
			AttackId = 8;
			if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x15, 0x16, 0x18, -1, -1, false))
			{
				EndAction(0);
			}
			return;
		case Sprout:
			ObjectFlags[0] |= Object::Sixteen | Object::NoPush;
			if (PlayToEnd(1, 0x1B))
			{
				if (Objects != nullptr)
				{
					Objects->MakeActor(FAlrauneBulb::Type, 0, *this, Body.Motion.Position, FacingX);
				}
				EndTask();
			}
			return;
		default:
			EndAction(0);
			return;
		}
	}

	bool FAlrauneMandragora::HoldStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// It eats what it holds until its eating box is gone: a grizzly is gone with it.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x17);
			}
			AnimationRate = Parameters.Float(Parameter::EatRate);
			if (!BoxCorner(EatBox, 0).has_value())
			{
				if (FRefinedObject* Held = HeldBody(); Held != nullptr && Edible(*Held))
				{
					++Eaten;
					Held->EndTask();
				}
				ReleaseHeld(0.0f, DownKinds::Launch(Parameters, 1));
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			return AnimationEnded();
		default:
			return false;
		}
	}
}
