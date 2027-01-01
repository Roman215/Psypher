#include "Simulation/Enemies/Grizzly.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** GRIZZLY.*: its idle, its scratches' rates and speeds, its combination's rate, its leap and dash, its rolls, its
		 * ranges and heights, its licking. */
		namespace Parameter
		{
			constexpr std::size_t IdleTime = 0xD88, FirstScratchRate = 0xD89, FirstScratchSpeed = 0xD8A;
			constexpr std::size_t SecondScratchRate = 0xD8B, SecondScratchSpeed = 0xD8C, ThirdScratchSpeed = 0xD8D;
			constexpr std::size_t UpperSpeed = 0xD8E, CombinationRate = 0xD8F, JumpScratchPace = 0xD90;
			constexpr std::size_t DashScratchPace = 0xD91, DashScratchLunge = 0xD92, RollPace = 0xD93;
			constexpr std::size_t ChargeRate = 0xD94, ChargeFrames = 0xD95, ChargeSpeed = 0xD96;
			constexpr std::size_t RangeNearest = 0xD97, RangeShort = 0xD98, RangeMiddle = 0xD99, RangeLong = 0xD9A;
			constexpr std::size_t FarHeight = 0xD9B, LimitHeight = 0xD9C;
			constexpr std::size_t LickTime = 0xD9E, LickTimeout = 0xD9F, LickOffset = 0xDA0;
		}

		/** Its attacks: the three scratches and the upward blow, the jumping and dashing scratches, the rolling charge
		 * and its late part, the licking. */
		constexpr int32 ScratchAttacks[] = {0x233, 0x234, 0x235};
		constexpr int32 UpperAttack = 0x236, JumpScratchAttack = 0x237, DashScratchAttack = 0x238;
		constexpr int32 ChargeAttack = 0x239, LateChargeAttack = 0x23A, LickAttack = 0x23C;
		/** Its scratches' poses (wind-up, strike, recovery), and the wave each raises for the wave-raising one. */
		constexpr int32 ScratchPoses[3][3] = {{0x2C, 0x2D, 0x2E}, {0x2F, 0x30, 0x31}, {0x32, 0x33, 0x34}};
		constexpr int32 ScratchWaves[] = {GrizzlyShot::OtherWave, GrizzlyShot::Wave, GrizzlyShot::OtherWave};
		/** The box of its hand; the gravity its pot and leap fly under. */
		constexpr uint32 HandBox = 3;
		constexpr float Pull = 0.7f;
		/** Its combination's after-images: one each fifth frame, held 20 frames, faded over 4, in their colour. */
		constexpr int32 AfterImageEvery = 5, AfterImageFrames = 20, AfterImageFade = 4;
		constexpr uint32 AfterImageColour = 0xC0FF2020u;

		/** Its animations by request (-1: none): its walk's own while it goes to lick, its downs' other set by the word
		 * its making drew. */
		struct FPose
		{
			int32 Request, Animation, Licking;
		};
		constexpr FPose Poses[] = {
			{10000, 2, 2}, {10001, 0x51, 0x51}, {10002, 0xF, 0x44}, {10003, 0xE, 0x43}, {10004, 0x10, 0x45},
			{10005, 0x11, 0x46}, {10007, 0x1B, 0x1B}, {10008, 0x1A, 0x1A}, {10009, 0x1C, 0x1C}, {10010, 0x1D, 0x1D},
			{10012, 0x15, 0x15}, {10013, 0x14, 0x14}, {10014, 0x16, 0x16}, {10015, 0x17, 0x17}, {10016, 99, 99},
			{10017, 100, 100}, {10018, 0x65, 0x65}, {10019, 0x68, 0x68}, {10020, 0x66, 0x66}, {10031, 8, 8},
			{10032, 7, 7}, {10033, 9, 9}, {10034, 10, 10}, {10046, 0x35, 0x35}, {10047, 0x36, 0x36},
			{10048, 0x37, 0x37}, {10050, 0x50, 0x50}, {10058, 0x5E, 0x5E}, {10059, 0x5F, 0x5F}, {10060, 0x60, 0x60},
			{10061, 0x50, 0x50}, {10062, 0xC, 0xC},
		};
		/** The downs' poses (10021-10023, 10028, 10029), five on for its other set. */
		constexpr int32 DownPoses[][2] = {{10021, 0x52}, {10022, 0x53}, {10023, 0x54}, {10028, 0x55}, {10029, 0x56}};

		bool Between(float Value, float One, float Other)
		{
			return std::min(One, Other) <= Value && Value <= std::max(One, Other);
		}
	}

	FGrizzly::FGrizzly(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FGrizzly::Forget(const FRefinedObject& Gone)
	{
		if (Prey == &Gone)
		{
			Prey = nullptr;
		}
		FRefinedEnemy::Forget(Gone);
	}

	int32 FGrizzly::MapAnimation(int32 Request)
	{
		for (const auto& [Number, Animation] : DownPoses)
		{
			if (Number == Request)
			{
				return Animation + ((Seed & 1u) != 0 ? 5 : 0);
			}
		}
		const bool bLicking = Action() == GrizzlyAction::Lick;
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return bLicking ? Pose.Licking : Pose.Animation;
			}
		}
		return -1;
	}

	std::array<float, 4> FGrizzly::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	int32 FGrizzly::ChoosePart(int32 StageLevel) const
	{
		if (Variant == WaveRaising)
		{
			return 0;
		}
		return StageLevel < 2 ? 1 : (StageLevel < 3 ? 2 : 0);
	}

	bool FGrizzly::GuardsHeldBack() const
	{
		return 1u < static_cast<uint32>(Part - 1);
	}

	bool FGrizzly::MayChooseAfter(uint16 Number) const
	{
		return FRefinedEnemy::MayChooseAfter(Number) || static_cast<uint16>(Number - GrizzlyAction::Roll) < 2;
	}

	void FGrizzly::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == GrizzlyShot::Wave || Kind == GrizzlyShot::OtherWave)
		{
			// A wave of the common effects, one of three strikes by a draw.
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = Kind == GrizzlyShot::Wave ? 0x91 : 0x8F;
			Look.Poses[4] = 0x92 + static_cast<int32>(Random.Next() % 3u);
		}
		else if (Kind == GrizzlyShot::HoneyPot)
		{
			// Its pot flies and breaks in its own body.
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x4C;
			Look.Poses[4] = 0x4D;
			Look.Poses[7] = 0x4D;
		}
	}

	FRefinedObject* FGrizzly::FindBound() const
	{
		if (Objects == nullptr)
		{
			return nullptr;
		}
		FActorQuery Query;
		Query.Source = this;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		FRefinedObject* Found = Objects->Query(Query);
		return Found != nullptr && Found->HasEffect(EffectKind::Bound) ? Found : nullptr;
	}

	int32 FGrizzly::Choose(const FTargetMeasure& Of)
	{
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const float Gap = Of.Gap, Rise = Of.Height;
		Combat::FWeightedChoices Choices;
		Choices.Add(ObjectAction::Idle, 0x7FFF);
		if (Between(Gap, Short, Long) && Rise < Limit)
		{
			Choices.Add(GrizzlyAction::Throw, 0x1999);
		}
		if (Gap < Middle && Rise < Limit)
		{
			Choices.Add(GrizzlyAction::RollingCharge, 0xCCC);
		}
		if (Between(Gap, Short, Long) && Rise < Far)
		{
			Choices.Add(GrizzlyAction::DashScratch, 0x1999);
		}
		if (Between(Gap, Short, Middle) && Between(Rise, Far, Limit))
		{
			Choices.Add(GrizzlyAction::JumpScratch, 0x1999);
		}
		if (Short <= Gap)
		{
			Choices.Add(ObjectAction::Walk, 0x1999);
		}
		else
		{
			if (Rise < Far)
			{
				Choices.Add(GrizzlyAction::Combination, 0x7AE);
			}
			if (Far <= Rise)
			{
				Choices.Add(ObjectAction::Walk, 0x1999);
			}
			else
			{
				Choices.Add(GrizzlyAction::Scratch, 0x6666);
				Choices.Add(GrizzlyAction::SecondScratch, 0x6666);
				Choices.Add(ObjectAction::Walk, 0x3333);
				Choices.Add(ObjectAction::Guard, 0x1999);
			}
		}
		return Choices.Pick(Random);
	}

	bool FGrizzly::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		// A body the honey binds about draws it to lick it (but not straight after a licking).
		if (Action() != GrizzlyAction::Lick)
		{
			if (FRefinedObject* Bound = FindBound())
			{
				Prey = Bound;
				Request(GrizzlyAction::Lick);
				return true;
			}
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Idle:
			IdleFrames = Parameters.Int(Parameter::IdleTime);
			break;
		case ObjectAction::Walk:
			// Within its short range it walks out to between its middle and long; else right up.
			return OrderWalk(Measure.Gap <= Short ? Combat::RandomBetween(Random, Middle, Long) : 0.0f, *Target, false);
		case GrizzlyAction::JumpScratch:
		case GrizzlyAction::DashScratch:
			Point = Measure.Place;
			break;
		case GrizzlyAction::RollingCharge:
		case GrizzlyAction::Throw:
			Point = Measure.Centre;
			break;
		case GrizzlyAction::Roll:
		{
			// It rolls past its target to the far side, facing the way it rolls.
			const float Way = Measure.bBehind ? -FacingX : FacingX;
			Point = Measure.Place;
			Point[0] = Way * (Target->ScaledWidth() + ScaledWidth()) + Point[0];
			FacingX = Way;
			break;
		}
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FGrizzly::ClassAction(uint16 Number)
	{
		bool bDone = false;
		switch (Number)
		{
		case GrizzlyAction::Scratch:
			bCutting = true;
			AttackId = ScratchAttacks[0];
			bDone = Scratch(0, Parameters.Float(Parameter::FirstScratchRate), 1, false);
			break;
		case GrizzlyAction::SecondScratch:
			bCutting = true;
			AttackId = ScratchAttacks[1];
			bDone = Scratch(1, Parameters.Float(Parameter::SecondScratchRate), 1, false);
			break;
		case GrizzlyAction::Combination:
			bCutting = true;
			bDone = Combination();
			break;
		case GrizzlyAction::JumpScratch:
			bCutting = true;
			AttackId = JumpScratchAttack;
			bDone = JumpScratch(Parameters.Float(Parameter::JumpScratchPace), 1, Point);
			break;
		case GrizzlyAction::DashScratch:
			if (Sequence.Steps()[1] == 0)
			{
				if (Ready(2, 1))
				{
					Sequence.SetStep(1, 1);
				}
				return;
			}
			if (Sequence.Steps()[1] != 1)
			{
				return;
			}
			AttackId = DashScratchAttack;
			bDone = DashScratch(Parameters.Float(Parameter::DashScratchPace), 2, Point);
			break;
		case GrizzlyAction::Roll:
			bDone = Roll(Parameters.Float(Parameter::RollPace), 1, Point);
			break;
		case GrizzlyAction::RollingCharge:
			bDone = RollingCharge(Parameters.Float(Parameter::ChargeSpeed), 1, Point,
				static_cast<uint32>(Parameters.Int(Parameter::ChargeFrames)));
			break;
		case GrizzlyAction::Throw:
			ThrowAction();
			return;
		case GrizzlyAction::Lick:
			Lick();
			return;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FGrizzly::Ready(uint32 Level, uint32 Nth)
	{
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(Nth < 3 ? static_cast<int32>(Nth) + 3 : 3);
		}
		return AnimationEnded();
	}

	bool FGrizzly::Scratch(int32 Which, float Rate, uint32 Level, bool bNoRecovery)
	{
		const std::size_t Speeds[] = {Parameter::FirstScratchSpeed, Parameter::SecondScratchSpeed,
			Parameter::ThirdScratchSpeed};
		const auto& Pose = ScratchPoses[Which];
		const bool bDone = AttackSequence(Rate, Parameters.Float(Speeds[Which]), 0.5f, Level, Pose[0], Pose[1],
			bNoRecovery ? -1 : Pose[2], -1, -1, false);
		// The wave-raising one sends a wave along the ground from its hand as it strikes.
		if (Variant == WaveRaising && ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
			{
				LaunchShot(ScratchWaves[Which], *Hand, {FacingX, 0.0f}, 0);
			}
		}
		return bDone;
	}

	bool FGrizzly::Upper(uint32 Level)
	{
		return AttackSequence(1.0f, Parameters.Float(Parameter::UpperSpeed), 0.5f, Level, 0x35, 0x36, 0x37, -1, -1, false);
	}

	bool FGrizzly::Combination()
	{
		constexpr uint32 Level = 1;
		const uint16 Step = Sequence.Steps()[Level];
		bool bNext = false;
		switch (Step)
		{
		case 0:
			bNext = Ready(Level + 1, 0);
			break;
		case 1:
		case 2:
		case 3:
		{
			RaiseAfterImage(Sequence.Ages()[0], AfterImageEvery, AfterImageFrames, AfterImageFade, AfterImageColour);
			const float Rate = Parameters.Float(Parameter::CombinationRate);
			AnimationRate = Rate;
			const int32 Which = Step - 1;
			AttackId = ScratchAttacks[Which];
			bNext = Scratch(Which, Rate, Level + 1, true);
			break;
		}
		case 4:
			AttackId = UpperAttack;
			return Upper(Level + 1);
		default:
			return false;
		}
		if (bNext)
		{
			Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
		}
		return false;
	}

	bool FGrizzly::JumpScratch(float Pace, uint32 Level, std::array<float, 2> Goal)
	{
		// A leap in whole frames, 30 at least, at its pace across.
		const uint32 Frames = std::max(30u, static_cast<uint32>(static_cast<int64>(DistanceAcrossTo(Goal[0]) / Pace)));
		const std::array<float, 2> Speed = LeapSpeedInFrames(Pull, Body.Motion.Position, Goal, Frames);
		return JumpAttack(5.0f, Level, MapAnimation(10016), MapAnimation(10017), 0x6A, 0x6B, 0x6C, MapAnimation(10019),
			MapAnimation(10020), Speed, false);
	}

	bool FGrizzly::DashScratch(float Pace, uint32 Level, std::array<float, 2> Goal)
	{
		Drag = 0.0f;
		const uint16 Step = Sequence.Steps()[Level];
		bool bNext = false;
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MapAnimation(10013));
				if (!LiesAhead(Goal[0]))
				{
					FacingX = -FacingX;
				}
			}
			bNext = AnimationEnded();
			break;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MapAnimation(10014));
				VelocityX = Pace * FacingX;
			}
			// Run until 150 short of the point beside its target.
			float Reach = ScaledWidth() + 150.0f;
			if (const FRefinedObject* Engagee = Engaged())
			{
				Reach = Reach + Engagee->ScaledWidth();
			}
			bNext = WithinReach({Goal[0] - Reach * FacingX, Goal[1]})
				|| (Body.Motion.ContactFlags & Contact::PushedToward) != 0;
			break;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6E);
			}
			VelocityX = Ease(VelocityX, Pace / 10.0f);
			bNext = AnimationEnded();
			break;
		case 3:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6F);
				SetVelocity({Parameters.Float(Parameter::DashScratchLunge) * FacingX, -8.0f});
			}
			ObjectFlags[0] |= Object::OwnMotion;
			const bool bStuck = 181u <= Sequence.Ages()[Level] && (Body.Motion.ContactFlags & Contact::PushedToward) != 0;
			bNext = WithinReach(Goal) || bStuck;
			break;
		}
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x70);
			}
			VelocityX = 0.0f < std::fabs(VelocityX) ? VelocityX * 0.05f : 0.0f;
			ObjectFlags[0] |= Object::OwnMotion;
			bNext = AnimationEnded();
			break;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x71);
				SetVelocity({0.0f, 0.0f});
			}
			return AnimationEnded();
		default:
			return false;
		}
		if (bNext)
		{
			Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
		}
		return false;
	}

	bool FGrizzly::Roll(float Pace, uint32 Level, std::array<float, 2> Goal)
	{
		constexpr int32 Rolling = 0x22;
		const float Slowing = Pace / static_cast<float>(BodySprite.SequenceDuration(Rolling));
		return Charge(Pace, 0.0f, 0.0f, Slowing, 1.0f, Level, 0x20, 0x21, Rolling, Goal, -1, -1, -1, true, false);
	}

	bool FGrizzly::RollingCharge(float Speed, uint32 Level, std::array<float, 2> Goal, uint32 ChargeFrames)
	{
		constexpr int32 Flash = 0x8E;
		constexpr float ChargeGravity = 0.07f;
		Drag = 0.0f;
		ObjectFlags[0] |= Object::OwnMotion | Object::Rising | Object::NoPush;
		const uint16 Step = Sequence.Steps()[Level];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x23);
				if (!LiesAhead(Goal[0]))
				{
					FacingX = -FacingX;
				}
			}
			ObjectFlags[0] |= Object::TwentyFour;
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x24);
			}
			AnimationRate = Parameters.Float(Parameter::ChargeRate);
			ObjectFlags[0] |= Object::TwentyFour;
			if (ChargeFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				// At its target's centre when that stands ahead between its short and long ranges; else its point.
				Prey = nullptr;
				std::array<float, 2> Aim = Goal;
				if (Target != nullptr && Target->CanBeTargeted())
				{
					const auto& Theirs = Target->Body.Motion.Position;
					const float Across = DistanceAcrossTo(Theirs[0]);
					const auto Bounds = Ranges();
					if (LiesAhead(Theirs[0]) && Between(Across, Bounds[1], Bounds[3]))
					{
						const std::array<float, 2> Centre = Target->DamageCentre();
						Aim = {NearerX(Body.Motion.Position[0], Centre[0]), Centre[1]};
					}
				}
				Point = Aim;
				const float Across = Aim[0] - Body.Motion.Position[0], Down = Aim[1] - Body.Motion.Position[1];
				const float Length = std::sqrt(Across * Across + Down * Down);
				std::array<float, 2> Velocity{0.0f, 0.0f};
				if (1.1920929e-07f <= Length)
				{
					const float Scale = Speed / Length;
					Velocity = {Across * Scale, Down * Scale};
				}
				SetVelocity(Velocity);
				const float Turn = Simulation::VectorAngle(Velocity, FacingX, DrawTurn);
				if (FStageEffect* Burst = RaiseCommonEffect(Flash))
				{
					Burst->Place = DamageCentre();
					Burst->Direction = {FacingX, 0.0f};
					Burst->Turn = Turn;
				}
			}
			AnimationRate = Parameters.Float(Parameter::ChargeRate);
			AttackId = ChargeAttack;
			Gravity = ChargeGravity;
			DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
			if (WithinReach(Point))
			{
				Sequence.SetStep(Level, Grounded() ? 4 : 3);
			}
			ObjectFlags[0] |= Object::Repellable;
			break;
		case 3:
			VelocityX = Ease(VelocityX, 0.5f, 10.0f);
			DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
			AttackId = 60u < Sequence.Ages()[Level] ? LateChargeAttack : ChargeAttack;
			if (Grounded())
			{
				Sequence.SetStep(Level, 4);
			}
			break;
		case 4:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x25);
				DrawTurn = 0.0f;
			}
			ObjectFlags[0] &= ~Object::Rising;
			Drag = 0.1f;
			const float Pace = std::fabs(VelocityX);
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			if (Pace <= 5.0f)
			{
				return false;
			}
			break;
		}
		default:
			return false;
		}
		// Dust behind it every tenth frame of the action near the floor.
		if (Sequence.Ages()[0] % 10u == 0 && HeightAboveFloor() < 30.0f)
		{
			RaiseFloorEffect(1, -100.0f);
		}
		return false;
	}

	void FGrizzly::ThrowAction()
	{
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x3F, 0x40, 0x41, -1, -1, false))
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
		// At its target's centre when that stands ahead between its middle and long ranges; else its point.
		Prey = nullptr;
		if (Target != nullptr && Target->CanBeTargeted())
		{
			const float Across = DistanceAcrossTo(Target->Body.Motion.Position[0]);
			const auto Bounds = Ranges();
			if (LiesAhead(Target->Body.Motion.Position[0]) && Between(Across, Bounds[2], Bounds[3]))
			{
				Point = Target->DamageCentre();
			}
		}
		const FShotRecord* Record = FindShot(GrizzlyShot::HoneyPot);
		const float Pace = Record != nullptr ? Record->Speed() : 10.0f;
		const std::array<float, 2> Way = LeapSpeedTo(Pace, Pull, *Hand, Point);
		if (FRefinedShot* Pot = LaunchShot(GrizzlyShot::HoneyPot, *Hand, Way, 0))
		{
			const float Speed = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
			Pot->SetSpeeds(Speed, 0.0f, Speed);
		}
	}

	void FGrizzly::Lick()
	{
		constexpr uint32 Level = 1;
		FRefinedObject* Licked = Engaged();
		const bool bBound = Licked != nullptr && Licked->HasEffect(EffectKind::Bound);
		const auto NearerTheView = [this](float X) { return Objects != nullptr ? Objects->NearerTheView(X) : X; };
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (!bBound)
			{
				EndAction(0);
				return;
			}
			// To the bound body; it gives up after a while.
			const std::array<float, 2> There{NearerTheView(Licked->Body.Motion.Position[0]), Licked->Body.Motion.Position[1]};
			if (Charge(0.0f, 1.0f, 6.0f, 0.5f, 1.0f, Level + 1, 0x43, 0x45, 0x46, There, -1, -1, -1, false, true))
			{
				Sequence.SetStep(Level, 1);
			}
			else if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::LickTimeout)))
				<= Sequence.Ages()[Level])
			{
				EndAction(0);
			}
			return;
		}
		case 1:
		{
			if (Licked == nullptr)
			{
				EndAction(0);
				return;
			}
			// The bind gone, it tumbles over.
			if (!bBound)
			{
				LastStriker = nullptr;
				LastStrikerAttack = -1;
				KnockDown(FacingX, 1, nullptr);
				return;
			}
			// Licking beside it, drawn to its side.
			ObjectFlags[0] |= Object::NoPush;
			const float Beside = NearerTheView(Licked->Body.Motion.Position[0] - Parameters.Float(Parameter::LickOffset) * FacingX);
			Body.Motion.Position[0] = Beside * 0.9f + Body.Motion.Position[0] * 0.1f;
			AttackId = LickAttack;
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x48, 0x49, 0x4A, -1, Parameters.Int(Parameter::LickTime), false))
			{
				EndAction(0);
			}
			return;
		}
		default:
			return;
		}
	}

	bool FGrizzly::CounterStep(uint32 Level)
	{
		AttackId = CounterAttack();
		return Upper(Level);
	}
}
