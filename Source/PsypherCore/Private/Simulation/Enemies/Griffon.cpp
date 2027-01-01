#include "Simulation/Enemies/Griffon.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <cmath>
#include <utility>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0xDA1, AirIdleFrames = 0xDA2, GroundSeconds = 0xDA3, AirSeconds = 0xDA4;
			constexpr std::size_t DashSpeed = 0xDA5, DashGain = 0xDA6, DashSlowing = 0xDA7;
			constexpr std::size_t StepAcross = 0xDA8, StepUp = 0xDA9;
			constexpr std::size_t ScratchRate = 0xDAA, PickRate = 0xDAB, PickSpeed = 0xDAC, PickSlowing = 0xDAD;
			constexpr std::size_t BackKickRate = 0xDAE, BackKickHold = 0xDAF, Snowballs = 0xDB0;
			constexpr std::size_t DivePace = 0xDB1, SkyDiveWait = 0xDB2, SkyDiveSpeed = 0xDB3, KickSpeed = 0xDB4;
			constexpr std::size_t CombinationRate = 0xDB5;
			constexpr std::size_t FeatherRate = 0xDB6, FeatherWindUp = 0xDB7, FeatherHold = 0xDB8;
			constexpr std::size_t FeatherPairs = 0xDB9, FeatherAngle = 0xDBA, FeatherDelay = 0xDBB;
			constexpr std::size_t TornadoInterval = 0xDBC, TornadoGather = 0xDBD, TornadoGravity = 0xDBE;
			constexpr std::size_t IceInterval = 0xDBF, IceChant = 0xDC0, IceFrames = 0xDC1, IceEvery = 0xDC2;
			constexpr std::size_t IceAngleBase = 0xDC3, IceAngleSpread = 0xDC4;
			constexpr std::size_t ThunderInterval = 0xDC5, ThunderChant = 0xDC6, ThunderFrames = 0xDC7;
			constexpr std::size_t ThunderScale = 0xDC8, ThunderPairs = 0xDC9, ThunderDelay = 0xDCA;
			constexpr std::size_t ThunderSpacing = 0xDCB, ThunderStep = 0xDCC;
			constexpr std::size_t RangeNearest = 0xDCD, RangeShort = 0xDCE, RangeMiddle = 0xDCF, RangeLong = 0xDD0;
			constexpr std::size_t FarHeight = 0xDD1, LimitHeight = 0xDD2, FlyHeight = 0xDD3;
			constexpr std::size_t AirMoveSpeed = 0xDD4, AirMoveGain = 0xDD5, AirMoveSlowing = 0xDD6;
			constexpr std::size_t AirDashSpeed = 0xDD7, AirDashGain = 0xDD8, AirDashSlowing = 0xDD9;
		}

		/** Its poses by the request each answers: on the ground, in the air (-1: none there). */
		struct FPose
		{
			int32 Request, Ground, Air;
		};
		constexpr FPose Poses[] = {
			{10000, 0xD, 0}, {10001, 0x55, 0x54}, {10002, 0x12, -1}, {10003, 0x11, -1}, {10004, 0x13, 0},
			{10005, 0x14, -1}, {10007, 0x16, -1}, {10008, 0x15, -1}, {10009, 0x17, 0}, {10010, 0x18, -1},
			{10012, 0x1A, -1}, {10013, 0x19, -1}, {10014, 0x1B, -1}, {10015, 0x1C, -1}, {10016, 0x2F, 0x2F},
			{10017, 0x30, 0x30}, {10018, 0x31, 0x31}, {10019, 0x34, 0x34}, {10020, 0x32, 0x32}, {10021, 0x4E, 0x4E},
			{10022, 0x4F, 0x4F}, {10023, 0x50, 0x50}, {10028, 0x52, 0x52}, {10029, 0x53, 0x53}, {10050, 0x56, 0x56},
			{10058, 0x57, 0x57}, {10059, 0x58, 0x58}, {10060, 0x59, 0x59}, {10061, 0x56, 0x56}, {10062, 0xF, 0x10},
			{20002, 0x35, 0x35}, {20003, 0x36, 0x36}, {20004, 0x37, 0x37}, {20005, 0x38, 0x38}, {20006, 0x39, 0x39},
			{20007, 0x3A, 0x3A}, {20008, 0x3B, 0x3B}, {20009, 0x3C, 0x3C},
		};

		/** Its attacks. */
		constexpr int32 PickAttack = 0x220, ScratchAttack = 0x221, FirstBlow = 0x222, SecondBlow = 0x223;
		constexpr int32 BackKickAttack = 0x224, DiveFalling = 0x225, DiveLanding = 0x226, KickAttack = 0x227;
		constexpr int32 SkyDiveFalling = 0x228, SkyDiveLanding = 0x229, FeatherAttack = 0x22B;
		/** Its ready pose and recovery, its scratches, its pick. */
		constexpr int32 ReadyPose = 0x5A, RecoveryPose = 0x5B;
		constexpr int32 FirstScratch[3] = {0x1E, 0x1F, 0x20}, SecondScratch[3] = {0x21, 0x22, 0x23};
		constexpr int32 PickPoses[3] = {0x26, 0x27, 0x28};
		/** Its glow as its ice bolts gather, and its sparkle as it waits to dive from the sky. */
		constexpr int32 IceGlow = 0x52, SkySparkle = 0x6D;
		constexpr float DegreesToRadians = 0.017453292f;
	}

	FGriffon::FGriffon(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		StateFrames = GroundTime();
		// The factory's set-up: its height within a spread of none.
		Height = Parameters.Float(Parameter::FlyHeight) + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FGriffon::GroundTime() const
	{
		return static_cast<int32>(static_cast<float>(Parameters.Int(Parameter::GroundSeconds)) * 60.0f);
	}

	int32 FGriffon::AirTime() const
	{
		return static_cast<int32>(static_cast<float>(Parameters.Int(Parameter::AirSeconds)) * 60.0f);
	}

	void FGriffon::Rise()
	{
		if (!bFlying)
		{
			StateFrames = AirTime();
			TornadoFrames = Parameters.Int(Parameter::TornadoInterval);
		}
		bFlying = true;
	}

	void FGriffon::Settle()
	{
		if (bFlying)
		{
			StateFrames = GroundTime();
		}
		bFlying = false;
	}

	int32 FGriffon::MapAnimation(int32 Request)
	{
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return bFlying ? Pose.Air : Pose.Ground;
			}
		}
		return -1;
	}

	std::array<float, 4> FGriffon::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	int32 FGriffon::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(bFlying ? Parameter::AirIdleFrames : Parameter::IdleFrames);
	}

	FMoveSpeeds FGriffon::WalkSpeeds() const
	{
		if (bFlying)
		{
			return {Parameters.Float(Parameter::AirMoveSpeed), Parameters.Float(Parameter::AirMoveGain),
				Parameters.Float(Parameter::AirMoveSlowing)};
		}
		return {3.0f, 0.4f, 0.2f};
	}

	FMoveSpeeds FGriffon::RunSpeeds() const
	{
		if (bFlying)
		{
			return {Parameters.Float(Parameter::AirDashSpeed), Parameters.Float(Parameter::AirDashGain),
				Parameters.Float(Parameter::AirDashSlowing)};
		}
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashGain),
			Parameters.Float(Parameter::DashSlowing)};
	}

	std::array<float, 2> FGriffon::StepSpeed() const
	{
		return {Parameters.Float(Parameter::StepAcross), -Parameters.Float(Parameter::StepUp)};
	}

	void FGriffon::ClassBeforeStep()
	{
		// Its clock runs always; its spell's wait but while it casts; its tornado's but while it raises one or casts.
		const uint16 Number = Action();
		if (0 < StateFrames)
		{
			--StateFrames;
		}
		if (Number != GriffonAction::Cast)
		{
			if (0 < SpellFrames)
			{
				--SpellFrames;
			}
			if (Number == GriffonAction::Tornado)
			{
				return;
			}
		}
		if (0 < TornadoFrames)
		{
			--TornadoFrames;
		}
	}

	void FGriffon::ActionChanging(uint16 Next)
	{
		// Knocked down, it comes to the ground.
		if (Next == ObjectAction::Down)
		{
			Settle();
		}
	}

	bool FGriffon::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = bFlying ? ChooseInAir(Measure) : ChooseOnGround(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight);
		switch (Chosen)
		{
		case -1:
			return false;
		case GriffonAction::Cast:
			// Its thunder, unless its target stands ahead within its long range and below its far height: then its ice
			// bolts as often.
			Spell = 1;
			if (!Measure.bBehind && Measure.Gap < Long && Measure.Height < Far && Random.Next() % 100u < 50u)
			{
				Spell = 0;
			}
			break;
		case GriffonAction::Dive:
			DivePoint = Measure.Centre;
			break;
		case ObjectAction::Walk:
		{
			// On the ground beyond its short range it walks right up; else to between its middle and long ranges.
			float Distance = 0.0f;
			if (bFlying || Measure.Gap <= Short)
			{
				Distance = Combat::RandomBetween(Random, Middle, Long);
			}
			return OrderWalk(Distance, *Target, false);
		}
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FGriffon::ChooseInAir(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Limit = Parameters.Float(Parameter::LimitHeight);
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		// Its time aloft up, it dives from the sky at a target below it, near and not too far below; else it comes down.
		if (StateFrames == 0)
		{
			if (Of.Below <= 0.0f || Long <= Of.Gap || Limit <= Of.Height)
			{
				return GriffonAction::Land;
			}
			return GriffonAction::SkyDive;
		}
		if (TornadoFrames == 0 && Of.Gap < Middle && Of.Height < Limit && Random.Next() % 100u < 30u)
		{
			return GriffonAction::Tornado;
		}
		// Within its short to long ranges, at a target level or below and not too far down, it slashes feathers more
		// often than not; outside them it walks.
		if (Short <= Of.Gap && Of.Gap <= Long)
		{
			if (0.0f <= Of.Below && Of.Height < Limit && Random.Next() % 100u < 60u)
			{
				return GriffonAction::FeatherSlash;
			}
		}
		else
		{
			return ObjectAction::Walk;
		}
		// Strayed from its height, it floats back to it.
		const float Off = std::fabs(HeightAboveFloor() - Height);
		return 30.0f < Off ? EnemyAction::FloatToHeight : -1;
	}

	int32 FGriffon::ChooseOnGround(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		if (Of.bBehind)
		{
			// Behind it and near, sometimes its back kick; else it turns.
			if (Of.Gap < Short && Of.Height < Limit && Random.Next() % 100u < 30u)
			{
				return GriffonAction::BackKick;
			}
			return ObjectAction::Turn;
		}
		// Its time on the ground up, near enough, it rises striking.
		if (StateFrames == 0 && Of.Gap < Middle)
		{
			return GriffonAction::RisingStrike;
		}
		if (SpellFrames == 0 && Of.Gap < Long && Of.Height < Limit && Random.Next() % 100u < 30u)
		{
			return GriffonAction::Cast;
		}
		if (Short <= Of.Gap)
		{
			if (Of.Gap < Long && Of.Height < Far)
			{
				constexpr int32 Choices[] = {GriffonAction::Dive, ObjectAction::Walk, EnemyAction::Hop};
				constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			return ObjectAction::Walk;
		}
		if (Far <= Of.Height)
		{
			constexpr int32 Choices[] = {EnemyAction::HopBack, ObjectAction::Walk};
			constexpr int32 Weights[] = {0xB332, 0x4CCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		constexpr int32 Choices[] = {GriffonAction::Scratch, GriffonAction::Pick, GriffonAction::Combination,
			EnemyAction::HopBack};
		constexpr int32 Weights[] = {0x7FFF, 0x6666, 0x3333, 0x1999};
		return Combat::WeightedPick(Random, Choices, Weights, 0x13331);
	}

	void FGriffon::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case GriffonAction::TakeOff:
			bDone = TakeOffStep(Level);
			break;
		case GriffonAction::Land:
		case GriffonAction::Touchdown:
			bDone = LandingStep(Level);
			break;
		case GriffonAction::Scratch:
			AttackId = ScratchAttack;
			bDone = ScratchStep(Level);
			break;
		case GriffonAction::Pick:
			AttackId = PickAttack;
			bDone = AttackSequence(Parameters.Float(Parameter::PickRate), Parameters.Float(Parameter::PickSpeed),
				Parameters.Float(Parameter::PickSlowing), Level, PickPoses[0], PickPoses[1], PickPoses[2], -1, -1, false);
			break;
		case GriffonAction::BackKick:
			AttackId = BackKickAttack;
			if (BackKickStep(Level))
			{
				EndAction(0);
			}
			KickSnowballs();
			return;
		case GriffonAction::Dive:
			bDone = DiveStep(Parameters.Float(Parameter::DivePace), Level);
			break;
		case GriffonAction::SkyDive:
			if (Sequence.OnEntry(0, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			bDone = SkyDiveStep(Level, SkyDiveFalling, SkyDiveLanding);
			break;
		case GriffonAction::FeatherSlash:
			AttackId = FeatherAttack;
			bDone = FeatherSlashStep(Level);
			break;
		case GriffonAction::Tornado:
			if (Sequence.OnEntry(0, true))
			{
				TornadoFrames = Parameters.Int(Parameter::TornadoInterval);
			}
			bDone = TornadoStep(Level, static_cast<uint32>(Parameters.Int(Parameter::TornadoGather)));
			break;
		case GriffonAction::RisingStrike:
			bDone = RisingStrikeStep(Level, false);
			break;
		case GriffonAction::Kick:
			AttackId = KickAttack;
			bDone = KickStep(Level);
			break;
		case GriffonAction::Combination:
			CombinationAction();
			return;
		case GriffonAction::Cast:
		{
			if (Sequence.OnEntry(0, true))
			{
				const int32 Wait = Spell == 1 ? Parameters.Int(Parameter::ThunderInterval)
					: Spell == 0 ? Parameters.Int(Parameter::IceInterval) : 60;
				SpellFrames = Wait;
			}
			const int32 Chant = Spell == 1 ? Parameters.Int(Parameter::ThunderChant)
				: Spell == 0 ? Parameters.Int(Parameter::IceChant) : 60;
			constexpr int32 ChantPose = 4, ReleasePose = 5, RecoveryAfter = 6;
			const int32 Glow = Spell == 0 ? 0xCF : (Spell == 1 ? 0xD1 : -1);
			bDone = CastSequence(Spell, ChantPose, -1, Chant, ReleasePose, -1, RecoveryAfter, {Glow});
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

	bool FGriffon::TakeOffStep(uint32 Level)
	{
		ObjectFlags[0] |= Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (Sequence.OnEntry(Level, true))
			{
				Rise();
				Body.Ground.VerticalVelocity = -1.0f;
			}
			constexpr int32 Rising = 0x5F;
			if (PlayToEnd(Level + 1, Rising))
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(MapAnimation(10000));
			}
			if (120u < Sequence.Ages()[Level])
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			break;
		default:
			break;
		}
		// Up ever faster until it stands its height above the floor.
		Body.Ground.VerticalVelocity = Hasten(Body.Ground.VerticalVelocity, 0.2f, 10.0f);
		if (HeightAboveFloor() < Height)
		{
			return false;
		}
		SetVelocity({0.0f, 0.0f});
		return true;
	}

	bool FGriffon::LandingStep(uint32 Level)
	{
		ObjectFlags[0] |= Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Down, slowing toward a steady fall, until near the floor.
			if (Sequence.OnEntry(Level, true))
			{
				Rise();
				ChangeAnimation(MapAnimation(10000));
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 6.0f;
			}
			if (HeightAboveFloor() < 100.0f)
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				Settle();
			}
			constexpr int32 Landing = 0x60;
			if (PlayToEnd(Level + 1, Landing))
			{
				return true;
			}
			break;
		}
		default:
			break;
		}
		Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, 0.1f, 1.0f);
		return false;
	}

	bool FGriffon::ScratchStep(uint32 Level)
	{
		const float Rate = Parameters.Float(Parameter::ScratchRate);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Ready, then one of its two scratches, even odds.
			if (PlayToEnd(Level + 1, ReadyPose))
			{
				Sequence.SetStep(Level, Random.Next() % 100u < 50u ? 2 : 1);
			}
			return false;
		case 1:
		case 2:
		{
			const int32* Scratch = Sequence.Steps()[Level] == 1 ? FirstScratch : SecondScratch;
			if (AttackSequence(Rate, 0.0f, 0.5f, Level + 1, Scratch[0], Scratch[1], Scratch[2], -1, -1, false))
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		}
		case 3:
			return PlayToEnd(Level + 1, RecoveryPose);
		default:
			return false;
		}
	}

	bool FGriffon::BackKickStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, ReadyPose))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			constexpr int32 Kick[3] = {0x45, 0x46, 0x47};
			if (AttackSequence(Parameters.Float(Parameter::BackKickRate), 0.0f, 0.5f, Level + 1, Kick[0], Kick[1],
				Kick[2], -1, Parameters.Int(Parameter::BackKickHold), false))
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		}
		case 2:
			return PlayToEnd(Level + 1, RecoveryPose);
		default:
			return false;
		}
	}

	void FGriffon::KickSnowballs()
	{
		if (!ShotPointPosed())
		{
			return;
		}
		std::optional<std::array<float, 2>> Foot = BoxCorner(3, 0);
		if (!Foot)
		{
			return;
		}
		std::array<float, 2> From = *Foot;
		From[1] = From[1] + -40.0f;
		const auto Quarter = GameQuarterSine();
		for (int32 Index = 0; Index < Parameters.Int(Parameter::Snowballs); ++Index)
		{
			// Up and back past straight up, turned by a draw.
			float X = 0.0f, Y = -1.0f;
			Simulation::TurnPoint(Quarter, FacingX * -0.2617994f, X, Y);
			const int32 Spread = Combat::RandomInt(Random, -10, 11);
			Simulation::TurnPoint(Quarter, static_cast<float>(Spread) * DegreesToRadians, X, Y);
			if (FRefinedShot* Ball = LaunchShot(GriffonShot::Snowball, From, {X, Y}))
			{
				const std::array<float, 2> Speeds = Ball->Speeds();
				Ball->SetStartSpeed(Combat::RandomBetween(Random, Speeds[0], Speeds[1]));
			}
		}
	}

	bool FGriffon::DiveStep(float Pace, uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, ReadyPose))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			constexpr float Pull = 0.7f;
			const std::array<float, 2> Speed = LeapSpeedTo(Pace, Pull, Body.Motion.Position, DivePoint);
			return LeapAttack(Pull, Level + 1, 0x2B, 0x2C, 0x2D, 0x2E, -1, Speed, DiveFalling, DiveLanding, -1);
		}
		default:
			return false;
		}
	}

	bool FGriffon::SkyDiveStep(uint32 Level, int32 FallingAttack, int32 LandingAttack)
	{
		ObjectFlags[0] |= Object::NoPush | Object::OwnMotion;
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Waiting aloft (its poses quickened), a sparkle about it every half second.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(MapAnimation(10000));
			}
			AnimationRate = 1.5f;
			if (static_cast<uint32>(Parameters.Int(Parameter::SkyDiveWait)) < Age)
			{
				Sequence.SetStep(Level, 1);
			}
			if (Sequence.Ages()[Level] % 30u == 0)
			{
				if (FStageEffect* Sparkle = RaiseOwnEffect(SkySparkle))
				{
					std::array<float, 2> At = DamageCentre();
					const float Across = ScaledWidth() * 1.5f;
					At[0] = Combat::RandomBetween(Random, -Across, Across) + At[0];
					At[1] = Combat::RandomBetween(Random, -30.0f, 60.0f) + At[1];
					Sparkle->Place = At;
					Sparkle->Direction[0] = (Random.Next() & 1u) != 0 ? 1.0f : -1.0f;
					Sparkle->Speed[1] = 0.8f;
					Sparkle->PlayFrames = 180;
				}
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x3E);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				// Down and ahead at its speed.
				SetAnimation(0x3F);
				std::array<float, 2> Way{FacingX, 0.5f};
				const float Speed = Parameters.Float(Parameter::SkyDiveSpeed);
				const float Length = std::sqrt(FacingX * FacingX + 0.25f);
				if (1.1920929e-07f <= Length)
				{
					const float Scale = Speed / Length;
					Way = {FacingX * Scale, Scale * 0.5f};
				}
				else
				{
					Way = {0.0f, 0.0f};
				}
				SetVelocity(Way);
			}
			AttackId = FallingAttack;
			if (Grounded())
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				Settle();
				SetAnimation(0x41);
			}
			Drag = 0.03f;
			AnimationRate = 0.5f;
			AttackId = LandingAttack;
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FGriffon::FeatherSlashStep(uint32 Level)
	{
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
			{
				// One feather straight ahead (down a little from the ground, up a little in the air), then its pairs
				// either side at their angle, each pair a little later.
				const std::array<float, 2> Way{FacingX, bFlying ? 0.3f : -0.7f};
				LaunchShot(GriffonShot::Feather, *Hand, Way);
				const int32 Angle = Parameters.Int(Parameter::FeatherAngle);
				const int32 Delay = Parameters.Int(Parameter::FeatherDelay);
				const auto Quarter = GameQuarterSine();
				int32 Up = Angle, Down = -Angle, Later = Delay;
				for (int32 Pair = Parameters.Int(Parameter::FeatherPairs); 0 < Pair; --Pair)
				{
					std::array<float, 2> Turned = Way;
					Simulation::TurnPoint(Quarter, static_cast<float>(Up) * DegreesToRadians, Turned[0], Turned[1]);
					LaunchShot(GriffonShot::Feather, *Hand, Turned, Later);
					Turned = Way;
					Simulation::TurnPoint(Quarter, static_cast<float>(Down) * DegreesToRadians, Turned[0], Turned[1]);
					LaunchShot(GriffonShot::Feather, *Hand, Turned, Later);
					Later += Delay;
					Down -= Angle;
					Up += Angle;
				}
			}
		}
		const int32 Shift = bFlying ? 3 : 0;
		return AttackSequence(Parameters.Float(Parameter::FeatherRate), 0.0f, 0.5f, Level, 0x66 + Shift, 0x67 + Shift,
			0x68 + Shift, Parameters.Int(Parameter::FeatherWindUp), Parameters.Int(Parameter::FeatherHold), false);
	}

	bool FGriffon::TornadoStep(uint32 Level, uint32 GatherFrames)
	{
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			if (PlayToEnd(Level + 1, 0x63))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x64);
			}
			if (GatherFrames < Age)
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				const std::array<float, 2> Way{FacingX, 0.0f};
				const std::array<float, 2> Ahead{ScaledWidth() * Way[0] + Body.Motion.Position[0],
					Body.Motion.Position[1]};
				LaunchShot(GriffonShot::Tornado, Ahead, Way);
			}
			if (60u < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			return PlayToEnd(Level + 1, 0x65);
		default:
			return false;
		}
	}

	bool FGriffon::RisingStrikeStep(uint32 Level, bool bStraightOn)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its crouch played, unless it goes straight on from a blow.
			if (Sequence.OnEntry(Level, true))
			{
				if (!bStraightOn)
				{
					SetAnimation(0x6F);
					if (!AnimationEnded())
					{
						return false;
					}
				}
			}
			else if (!AnimationEnded())
			{
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				// Up with a gust at half as large again.
				SetAnimation(0x70);
				Body.Ground.VerticalVelocity = -4.0f;
				Rise();
				if (FRefinedShot* Gust = LaunchShot(GriffonShot::Gust, Body.Motion.Position, {FacingX, 0.0f}))
				{
					Gust->Rescale({1.5f, 1.5f});
				}
			}
			ObjectFlags[0] |= Object::OwnMotion;
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FGriffon::KickStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
				SetAnimation(0x74);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				// Down at 45 degrees ahead, at its speed.
				float X = 1.0f, Y = 0.0f;
				Simulation::TurnPoint(GameQuarterSine(), FacingX * 0.7853982f, X, Y);
				const float Speed = Parameters.Float(Parameter::KickSpeed);
				const float Length = std::sqrt(X * X + Y * Y);
				if (1.1920929e-07f <= Length)
				{
					const float Scale = Speed / Length;
					SetVelocity({X * Scale, Y * Scale});
				}
				else
				{
					SetVelocity({0.0f, 0.0f});
				}
				SetAnimation(0x75);
			}
			if (Grounded() || AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
				SetAnimation(0x76);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FGriffon::CombinationAction()
	{
		constexpr uint32 Inner = 2;
		switch (Sequence.Steps()[1])
		{
		case 0:
			AttackId = FirstBlow;
			if (AttackSequence(Parameters.Float(Parameter::CombinationRate), 0.0f, 0.5f, Inner, FirstScratch[0],
				FirstScratch[1], FirstScratch[2], -1, -1, false))
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				Body.Motion.ContactFlags &= ~Contact::Struck;
			}
			AttackId = SecondBlow;
			if (AttackSequence(1.0f, 0.0f, 0.5f, Inner, -1, SecondScratch[1], SecondScratch[2], -1, -1, false))
			{
				// Its pick on the ground's clock; its time up, it rises striking instead.
				Sequence.SetStep(1, StateFrames != 0 ? 2 : 3);
			}
			return;
		case 2:
			AttackId = PickAttack;
			if (AttackSequence(Parameters.Float(Parameter::PickRate), Parameters.Float(Parameter::PickSpeed),
				Parameters.Float(Parameter::PickSlowing), Inner, -1, PickPoses[1], PickPoses[2], -1, -1, false))
			{
				EndAction(0);
			}
			return;
		case 3:
			if (RisingStrikeStep(Inner, true))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FGriffon::CastSpell(uint32 Level, int32 Which)
	{
		if (Which == 1)
		{
			return Thunder(Level);
		}
		if (Which == 0)
		{
			return IceBolts(Level);
		}
		return true;
	}

	bool FGriffon::IceBolts(uint32 Level)
	{
		const uint32 Age = Sequence.Ages()[Level];
		if (static_cast<uint32>(Parameters.Int(Parameter::IceFrames)) < Age)
		{
			return true;
		}
		const float Ahead = FacingX * 50.0f;
		if (Sequence.OnEntry(Level, true))
		{
			if (FStageEffect* Glow = RaiseCommonEffect(IceGlow))
			{
				Glow->Attach(*this, true, Action());
				Glow->Offset = {Ahead, -280.0f};
			}
		}
		if (Sequence.Ages()[Level] < 61u)
		{
			return false;
		}
		if (Sequence.Ages()[Level] % static_cast<uint32>(Parameters.Int(Parameter::IceEvery)) == 0)
		{
			// Each from over its head, thrown down ahead at an angle within its spread (a draw).
			const std::array<float, 2> From{Ahead + Body.Motion.Position[0], Body.Motion.Position[1] + -280.0f};
			const float Base = Parameters.Float(Parameter::IceAngleBase);
			float Angle = Combat::RandomBetween(Random, 0.0f, Parameters.Float(Parameter::IceAngleSpread)) + Base;
			if (0.0f < FacingX)
			{
				Angle = Angle + -45.0f;
			}
			float X = FacingX, Y = 1.0f;
			Simulation::TurnPoint(GameQuarterSine(), Angle * DegreesToRadians, X, Y);
			LaunchShot(GriffonShot::IceBolt, From, {X, Y});
		}
		return false;
	}

	bool FGriffon::Thunder(uint32 Level)
	{
		if (static_cast<uint32>(Parameters.Int(Parameter::ThunderFrames)) < Sequence.Ages()[Level])
		{
			return true;
		}
		if (Sequence.OnEntry(Level, true))
		{
			// A row of strikes either way along the ground from it, each further and later.
			const int32 Count = Parameters.Int(Parameter::ThunderPairs);
			const int32 Delay = Parameters.Int(Parameter::ThunderDelay);
			const float Spacing = Parameters.Float(Parameter::ThunderSpacing);
			const float Step = Parameters.Float(Parameter::ThunderStep);
			LaunchGroundRow(GriffonShot::Thunder, Body.Motion.Position, Spacing, Step, 1.0f, 0.0f, Count, 0, Delay, 1);
			LaunchGroundRow(GriffonShot::Thunder, Body.Motion.Position, -Spacing, Step, 1.0f, 0.0f, Count, 0, Delay, 1);
		}
		return false;
	}

	void FGriffon::DressShot(int32 Kind, FShotLook& Look)
	{
		const auto Own = [this, &Look]
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
		};
		const auto CommonEffects = [this, &Look]
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		};
		switch (Kind)
		{
		case GriffonShot::Gust:
			Own();
			Look.Poses[3] = 0x71;
			return;
		case GriffonShot::Feather:
		case GriffonShot::ReturnedFeather:
			// A feather struck back flies on as the other kind.
			Own();
			Look.Poses[3] = 0x6C;
			Look.Poses[4] = Look.Poses[5] = Look.Poses[6] = Look.Poses[7] = 0x6D;
			if (Kind != GriffonShot::ReturnedFeather)
			{
				Look.ReflectKind = GriffonShot::ReturnedFeather;
			}
			return;
		case GriffonShot::Snowball:
		{
			// One of its four snowballs, by a draw.
			constexpr int32 Balls[] = {0x48, 0x49, 0x4A, 0x4B};
			constexpr int32 Weights[] = {0x3FFF, 0x3FFF, 0x3FFF, 0x3FFF};
			const int32 Ball = Combat::WeightedPick(Random, Balls, Weights, 0xFFFC);
			Own();
			Look.Poses[3] = Ball;
			Look.Poses[4] = Look.Poses[5] = Look.Poses[6] = 0x4D;
			Look.Poses[7] = 0x4C;
			return;
		}
		case GriffonShot::Tornado:
			CommonEffects();
			Look.Poses[3] = 0x1C;
			Look.Gravity = Parameters.Float(Parameter::TornadoGravity);
			return;
		case GriffonShot::IceBolt:
			// The common effects' ice, each of a pair drawn.
			CommonEffects();
			Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) + 0x53;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x55;
			Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) + 0x57;
			Look.Poses[5] = static_cast<int32>(Random.Next() & 1u) + 0x57;
			Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) + 0x57;
			Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) + 0x57;
			return;
		case GriffonShot::Thunder:
		{
			// One of four bolts (a draw), at its scale.
			const int32 Bolt = static_cast<int32>(Random.Next() & 3u);
			CommonEffects();
			Look.Poses[0] = 0xAE + Bolt;
			Look.Poses[3] = 0xB2 + Bolt;
			const float Scale = Parameters.Float(Parameter::ThunderScale);
			Look.Scale = std::array<float, 2>{Scale, Scale};
			return;
		}
		default:
			return;
		}
	}
}
