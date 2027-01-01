#include "Simulation/Enemies/WizardEye.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Shots/RefinedShot.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** WIZARDEYE.*: its move, its height, its beam's homing, its tackle, its roll and its ranges and heights. */
		namespace Parameter
		{
			constexpr std::size_t MoveSpeed = 0xA5C, MoveAcceleration = 0xA5D, MoveDeceleration = 0xA5E;
			constexpr std::size_t FlyHeight = 0xA5F, FlyHeightSpread = 0xA60;
			constexpr std::size_t BeamWait = 0xA61, BeamSteer = 0xA62, BeamTurn = 0xA63;
			constexpr std::size_t TackleSpeed = 0xA64, TackleDeceleration = 0xA65, RollFrames = 0xA66;
			constexpr std::size_t RangeNearest = 0xA67, RangeShort = 0xA68, RangeMiddle = 0xA69, RangeLong = 0xA6A;
			constexpr std::size_t FarHeight = 0xA6B, LimitHeight = 0xA6C;
		}

		/** Its attacks: the wizard eye's tackle and roll, the beholder's. */
		constexpr int32 TackleAttack = 0x712, RollAttack = 0x713;
		constexpr int32 BeholderTackleAttack = 0x715, BeholderRollAttack = 0x716;
		/** The box its shot point is, its approach's animation rate, the gravity it drops under once felled. */
		constexpr uint32 ShotBox = 3;
		constexpr float ApproachRate = 1.5f, FallPull = 0.35f;

		/** Its animations by request (-1: none). Its staggers are none once it has no hit points. */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 10}, {10001, 0x1C}, {10003, 0xD}, {10004, 0x13}, {10005, 0x15}, {10008, 0xC}, {10009, 2},
			{10010, 4}, {10028, 0x3A}, {10029, 0x39}, {10030, 0x1D}, {10050, 0x1A}, {10051, 0x1B}, {10061, 0x1A},
			{10062, 0xB},
		};
		constexpr FPose Staggers[] = {{10021, 0x33}, {10022, 0x34}, {10023, 0x35}};

		/**
		 * The beam's steps beyond the first, five a way: up (from step 1), level (from 6), down (from 11). Each its
		 * pose (-1: none, on at once); the third looses the shot, its way across its facing and down this much.
		 */
		constexpr uint16 BeamUp = 1, BeamLevel = 6, BeamDownward = 11;
		constexpr int32 BeamPoses[] = {0xC, 6, 7, 8, 4, -1, 0xF, 0x10, 0x11, -1, 0xD, 0x17, 0x18, 0x19, 0x15};
		constexpr float BeamSlope[] = {-1.0f, 0.0f, 1.0f};

		/** Its choice tables: the walk or its roll; beam, tackle or roll (near and level; near and higher; further); a
		 * walk or nothing. */
		constexpr int32 WalkOrRoll[] = {ObjectAction::Walk, WizardEyeAction::Roll};
		constexpr int32 WalkOrRollWeights[] = {0xB332, 0x4CCC};
		constexpr int32 Attacks[] = {WizardEyeAction::Beam, WizardEyeAction::Tackle, WizardEyeAction::Roll};
		constexpr int32 NearLevelWeights[] = {0x7FFF, 0x4CCC, 0x3333};
		constexpr int32 NearHigherWeights[] = {0x7FFF, 0x6666, 0x1999};
		constexpr int32 FurtherWeights[] = {0x9999, 0x6666, 0xCCC};
		constexpr int32 WalkOrNothing[] = {ObjectAction::Walk, -1};
		constexpr int32 WalkOrNothingWeights[] = {0x6666, 0x9999};
	}

	FWizardEye::FWizardEye(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within its spread.
		const float Spread = Parameters.Float(Parameter::FlyHeightSpread);
		Height = Parameters.Float(Parameter::FlyHeight) + Combat::RandomBetween(Random, -Spread, Spread);
	}

	int32 FWizardEye::MapAnimation(int32 Request)
	{
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return Pose.Animation;
			}
		}
		for (const FPose& Pose : Staggers)
		{
			if (Pose.Request == Request)
			{
				return HitPoints != 0 ? Pose.Animation : -1;
			}
		}
		return -1;
	}

	std::array<float, 4> FWizardEye::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FWizardEye::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveAcceleration),
			Parameters.Float(Parameter::MoveDeceleration)};
	}

	bool FWizardEye::Hovers() const
	{
		// Not while it looses its beam or tackles.
		return (Action() & 0xFFFEu) != WizardEyeAction::Beam && FRefinedEnemy::Hovers();
	}

	void FWizardEye::ClassFrameFlags()
	{
		ObjectFlags[0] |= Object::PassesMovingFloors;
	}

	void FWizardEye::DressShot(int32 Kind, FShotLook& Look)
	{
		const bool bHoming = Kind == WizardEyeShot::Beam || Kind == WizardEyeShot::BeholderBeam;
		if (!bHoming && Kind != WizardEyeShot::PlainBeam && Kind != WizardEyeShot::BeholderPlainBeam)
		{
			return;
		}
		// Its own body's beam, homing on its target after a wait for some frames (as a homing shot: the beholder's is
		// not one).
		Look = FShotLook{};
		Look.Animations = &Animations;
		Look.Poses[3] = 0x20;
		for (std::size_t Index = 4; Index <= 8; ++Index)
		{
			Look.Poses[Index] = 0x22;
		}
		if (bHoming)
		{
			Look.Homing.Target = Engaged;
			Look.Homing.Wait = static_cast<int32>(Parameters.Float(Parameter::BeamWait));
			Look.Homing.Steer = static_cast<int32>(Parameters.Float(Parameter::BeamSteer));
			Look.Homing.Turn = Parameters.Float(Parameter::BeamTurn);
		}
	}

	int32 FWizardEye::Choose(const FTargetMeasure& Of)
	{
		using namespace WizardEyeAction;
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		if (Of.Gap <= Nearest)
		{
			// Right beside it: a walk away, or its roll when not far below.
			return Of.Height <= Far ? Combat::WeightedPick(Random, WalkOrRoll, WalkOrRollWeights, 0xFFFE)
				: ObjectAction::Walk;
		}
		if (Of.Gap <= Short)
		{
			if (Limit < Of.Height)
			{
				return Combat::WeightedPick(Random, WalkOrNothing, WalkOrNothingWeights, 0xFFFF);
			}
			return Of.Height <= Far ? Combat::WeightedPick(Random, Attacks, NearLevelWeights, 0xFFFE)
				: Combat::WeightedPick(Random, Attacks, NearHigherWeights, 0xFFFE);
		}
		if (Of.Gap <= Middle)
		{
			return Of.Height <= Limit ? Combat::WeightedPick(Random, Attacks, FurtherWeights, 0x10CCB)
				: Combat::WeightedPick(Random, WalkOrNothing, WalkOrNothingWeights, 0xFFFF);
		}
		return Of.Gap < Long ? Beam : ObjectAction::Walk;
	}

	bool FWizardEye::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
			// Too near or too far, it moves to between its middle and long ranges; else in to its short range.
			return OrderWalk(Measure.Gap <= Short || Long < Measure.Gap ? Combat::RandomBetween(Random, Middle, Long)
				: Short, *Target, false);
		case WizardEyeAction::Tackle:
			// Through its target, its middle range beyond it.
			Point = {Measure.Place[0] + Middle * Measure.Side, Measure.Place[1]};
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	bool FWizardEye::PlayBeam(uint32 At)
	{
		const uint16 Step = Sequence.Steps()[At];
		const auto Next = [this, At, Step] { Sequence.SetStep(At, static_cast<uint16>(Step + 1)); };
		if (Step == 0)
		{
			// Its way by where its target's centre is: up at one above it beyond its far height, down at one below it
			// within its middle range across, else level.
			uint16 Way = BeamLevel;
			if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0]))
			{
				const std::array<float, 2> Centre = Engaged->DamageCentre();
				const float Own = Body.Motion.Position[1];
				if (Centre[1] < Own)
				{
					Way = Parameters.Float(Parameter::FarHeight) < std::fabs(Own - Centre[1]) ? BeamUp : BeamLevel;
				}
				else if (DistanceAcrossTo(Centre[0]) < Ranges()[2])
				{
					Way = BeamDownward;
				}
			}
			Sequence.SetStep(At, Way);
			return false;
		}
		if (15 < Step)
		{
			return false;
		}
		const uint32 Stage = (Step - 1u) % 5u;
		const int32 Pose = BeamPoses[Step - 1u];
		if (Sequence.OnEntry(At, true))
		{
			if (Pose < 0)
			{
				// A way without this pose goes on at once, or is done.
				if (Stage == 4)
				{
					return true;
				}
				Next();
				return false;
			}
			SetAnimation(Pose);
		}
		if (AnimationEnded())
		{
			if (Stage == 4)
			{
				return true;
			}
			Next();
			return false;
		}
		// Its third pose looses the beam from its shot point, the moment the point is posed.
		if (Stage == 2 && ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Muzzle = BoxCorner(ShotBox, 0))
			{
				LaunchShot(Variant == Beholder ? WizardEyeShot::BeholderBeam : WizardEyeShot::Beam, *Muzzle,
					{FacingX, BeamSlope[(Step - 1u) / 5u]}, 0);
			}
		}
		return false;
	}

	bool FWizardEye::PlayTackle(uint32 At)
	{
		switch (Sequence.Steps()[At])
		{
		case 0:
			if (Sequence.OnEntry(At, true))
			{
				// To its target's height, where it stands across, when its target is ahead.
				ChangeAnimation(10000);
				Approach = Body.Motion.Position;
				if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0]))
				{
					Approach[1] = Engaged->Body.Motion.Position[1];
				}
			}
			AnimationRate = ApproachRate;
			if (!WithinReach(Approach, true))
			{
				SteerToward(Approach, WalkSpeeds(), true, false);
			}
			else
			{
				Sequence.SetStep(At, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(At, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			// Across at its own height to its point.
			return Charge(Parameters.Float(Parameter::TackleSpeed), 0.0f, 0.0f,
				Parameters.Float(Parameter::TackleDeceleration), 1.0f, At + 1, 0x25, 0x27, 0x28,
				{Point[0], Body.Motion.Position[1]}, -1, Variant == Beholder ? BeholderTackleAttack : TackleAttack, -1,
				false, false);
		default:
			return false;
		}
	}

	void FWizardEye::ClassAction(uint16 Number)
	{
		using namespace WizardEyeAction;
		constexpr uint32 At = 1;
		switch (Number)
		{
		case Beam:
			if (PlayBeam(At))
			{
				EndAction(0);
			}
			return;
		case Tackle:
			if (PlayTackle(At))
			{
				// Below its height, it floats back up to it.
				if (HeightAboveFloor() < Height)
				{
					Request(EnemyAction::FloatToHeight);
				}
				else
				{
					EndAction(0);
				}
			}
			return;
		case Roll:
			AttackId = Variant == Beholder ? BeholderRollAttack : RollAttack;
			if (AttackSequence(1.0f, 0.0f, 0.5f, At, 0x2A, 0x2C, 0x2D, -1,
				static_cast<int32>(Parameters.Float(Parameter::RollFrames)), false))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FWizardEye::DeathSequence(uint32 Level)
	{
		// It moves itself, no longer floating: its fall played, it drops to the floor and plays its end.
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[0] &= ~Object::Floating;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			ObjectFlags[0] |= Object::TwentyFour;
			if (PlayToEnd(Level + 1, 0x1D))
			{
				SetVelocity({0.0f, 0.0f});
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x1E);
			}
			Gravity = FallPull;
			if (Grounded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			return PlayToEnd(Level + 1, 0x1F);
		default:
			return false;
		}
	}
}
