#include "Simulation/Enemies/PhoenixRider.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Elemental.h"
#include "Simulation/Enemies/PhoenixRiderParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = PhoenixRiderParameter;
	using PhoenixRiderParameter::Frames;

	namespace
	{
		/** Its hand: the box its waves, volcano and bolts leave from. */
		constexpr uint32 HandBox = 3;
		/** The pull its jumping wing roll leaps under. */
		const float LeapPull = std::bit_cast<float>(0x3F333333u);
		/** Its attacks: the tackle's charge and end; the swing down, the volcanic swing; the wing, its roll and its
		 * call's; the thrust's two. */
		constexpr int32 TackleAttack = 0x556, TackleEndAttack = 0x557, SwingDownAttack = 0x558,
			VolcanicAttack = 0x559, WingAttack = 0x55B, CallAttack = 0x55C, ThrustHoldAttack = 0x55D,
			RollingFireAttack = 0x55E, ThrustAttack = 0x55F;
		/** The actions its footlight never shows in: none, knocked down, getting up, lying, the downs. */
		constexpr uint32 FootlightHidden = 0x3600D001u;
	}

	FPhoenixRider::FPhoenixRider(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		VolcanicWait = static_cast<int32>(Parameters.Float(Parameter::VolcanicRest));
		PhoenixWait = static_cast<int32>(Parameters.Float(Parameter::PhoenixRest));
		// The factory's set-up: its height, its fly height within a spread of none.
		Height = Parameters.Float(Parameter::FlyHeight) + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FPhoenixRider::MapAnimation(int32 Request)
	{
		// Aloft, on the ground.
		const auto Either = [this](int32 Aloft, int32 OnGround) { return bAloft ? Aloft : OnGround; };
		switch (Request)
		{
		case 10000: return Either(0x43, 0);
		case 10001: return Either(0x46, 0x35);
		case 10002:
		case 10012: return Either(-1, 6);
		case 10003: return Either(-1, 3);
		case 10004: return Either(0x43, 4);
		case 10005: return Either(-1, 5);
		case 10007: return Either(-1, 9);
		case 10008: return Either(-1, 8);
		case 10009: return Either(0x43, -1);
		case 10010: return Either(-1, 0xB);
		case 10013: return Either(-1, 0xC);
		case 10014: return Either(0x43, 0xD);
		case 10015: return Either(-1, 0xE);
		case 10016: return 0x2D;
		case 10017: return 0x2E;
		case 10018:
		case 10019: return 0x2F;
		case 10020: return 0x30;
		case 10021: return 0x3C;
		case 10022: return 0x3D;
		case 10023: return 0x3E;
		case 10028: return HitPoints != 0 ? 0x3F : 0x40;
		case 10029: return 0x41;
		case 10031: return Either(-1, 0x31);
		case 10032: return Either(-1, 0x32);
		case 10033: return Either(-1, 0x33);
		case 10034: return Either(-1, 0x34);
		case 10047: return Either(-1, 0x21);
		case 10050:
		case 10061: return 0x3B;
		case 10058: return Either(-1, 0x36);
		case 10059: return Either(-1, 0x37);
		case 10060: return Either(-1, 0x38);
		case 10062: return Either(0x45, 2);
		case 20006: return 0x29;
		case 20007: return 0x2A;
		case 20008: return 0x2B;
		case 20009: return 0x2C;
		default: return -1;
		}
	}

	void FPhoenixRider::AnimationSet()
	{
		// Its tackle's end on the ground raises its own dust, standing where it stands while the action lasts.
		if (BodySprite.Animation == 0x12)
		{
			if (FStageEffect* Dust = RaiseOwnEffect(0x13))
			{
				Dust->Attach(*this, true, Action());
			}
		}
	}

	void FPhoenixRider::DressShot(int32 Kind, FShotLook& Look)
	{
		const auto Own = [this, &Look](int32 Flying)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = Flying;
		};
		const auto Common = [this, &Look](int32 Flying)
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = Flying;
		};
		switch (Kind)
		{
		case PhoenixRiderShot::Volcano:
			Own(0x1C);
			Look.Poses[8] = 0x1D;
			Look.DrawLayer = 1;
			return;
		case PhoenixRiderShot::Dive:
		{
			Own(0x50);
			const float Scale = Parameters.Float(Parameter::DiveScale);
			Look.Scale = std::array<float, 2>{Scale, Scale};
			return;
		}
		case PhoenixRiderShot::BounceOut:
		{
			Own(0x4F);
			const float Scale = Parameters.Float(Parameter::BounceOutScale);
			Look.Scale = std::array<float, 2>{Scale, Scale};
			return;
		}
		case PhoenixRiderShot::GroundFire:
			Common(0x82);
			Look.Poses[0] = 0x81;
			return;
		case PhoenixRiderShot::Bolt:
		{
			Common(-1);
			// Each pose one of a pair, by a draw, in the look's order.
			Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) | 0x42;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) | 0x44;
			Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) | 0x46;
			Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) | 0x46;
			Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) | 0x46;
			Look.Homing.Target = Engaged;
			Look.Homing.Wait = static_cast<int32>(Parameters.Float(Parameter::BoltWait));
			Look.Homing.Turn = Parameters.Float(Parameter::BoltTurn);
			return;
		}
		case PhoenixRiderShot::Lava:
			Common(static_cast<int32>(Random.Next() & 1u) + 0xB);
			return;
		case PhoenixRiderShot::Tornado:
			Common(0x18);
			Look.Gravity = Parameters.Float(Parameter::TornadoGravity);
			return;
		case PhoenixRiderShot::Smash:
			Common(static_cast<int32>(Random.Next() & 1u) + 0x2B);
			return;
		case PhoenixRiderShot::Wave:
			Common(static_cast<int32>(Random.Next() & 1u) + 0x35);
			return;
		default:
			return;
		}
	}

	std::array<float, 4> FPhoenixRider::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort), Parameters.Float(Parameter::RangeMiddle),
			Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FPhoenixRider::WalkSpeeds() const
	{
		return bAloft
			? FMoveSpeeds{Parameters.Float(Parameter::FlyWalkPace), Parameters.Float(Parameter::FlyWalkGain), Parameters.Float(Parameter::FlyWalkSlowing)}
			: FMoveSpeeds{Parameters.Float(Parameter::WalkPace), Parameters.Float(Parameter::WalkGain), Parameters.Float(Parameter::WalkSlowing)};
	}

	FMoveSpeeds FPhoenixRider::RunSpeeds() const
	{
		return bAloft
			? FMoveSpeeds{Parameters.Float(Parameter::FlyRunPace), Parameters.Float(Parameter::FlyRunGain), Parameters.Float(Parameter::FlyRunSlowing)}
			: FMoveSpeeds{Parameters.Float(Parameter::RunPace), Parameters.Float(Parameter::RunGain), Parameters.Float(Parameter::RunSlowing)};
	}

	int32 FPhoenixRider::IdleChoiceFrames(uint16) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleWait));
	}

	void FPhoenixRider::ClassBeforeStep()
	{
		if (0 < VolcanicWait)
		{
			--VolcanicWait;
		}
		if (0 < PhoenixWait)
		{
			--PhoenixWait;
		}
		if (0 < GroundFireWait)
		{
			--GroundFireWait;
		}
		UpdateFootlight();
	}

	void FPhoenixRider::UpdateFootlight()
	{
		const float Above = HeightAboveFloor();
		const float Limit = Parameters.Float(Parameter::FootlightHeight);
		const uint16 Number = Action();
		bool bShows = !(Number < 30 && ((FootlightHidden >> Number) & 1u) != 0) && HitPoints != 0;
		if (bShows && Limit < Above)
		{
			bShows = false;
		}
		if (Footlight == nullptr)
		{
			if (bShows)
			{
				if (FStageEffect* Glow = RaiseOwnEffect(1))
				{
					Footlight.Hold(*Glow);
					Glow->AttachAtFoot(*this, true, -1, Limit);
					Glow->Scale = {0.0f, 0.0f};
					Glow->Layer = 1;
				}
			}
			return;
		}
		// Full on the floor, none at its height's limit.
		const float Share = 1.0f - Above / Limit;
		const float Size = 0.0f <= Share ? std::min(1.0f, Share) : 0.0f;
		Footlight->Scale = {Size, Size};
		if (!bShows)
		{
			Footlight->PlayFrames = 1;
		}
	}

	void FPhoenixRider::ActionChanging(uint16 Next)
	{
		// Knocked down, it falls off its phoenix.
		if (Next == 12)
		{
			bAloft = false;
		}
	}

	FStageEffect* FPhoenixRider::RaiseStunEffect()
	{
		constexpr int32 OwnStars = 0x39;
		return RaiseOwnEffect(OwnStars);
	}

	void FPhoenixRider::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		const FRefinedShot* Shot = Gone.AsShot();
		if (Shot != nullptr && Shot->Kind() == PhoenixRiderShot::BounceOut && Shot->Owner() == this)
		{
			VolcanicWait = static_cast<int32>(Parameters.Float(Parameter::VolcanicRest));
		}
		if (Volcano == &Gone)
		{
			Volcano = nullptr;
		}
		if (DiveShot == &Gone)
		{
			DiveShot = nullptr;
		}
	}

	bool FPhoenixRider::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		const int32 Chosen = bAloft ? ChooseAloft(Of) : ChooseOnGround(Of);
		const auto Bounds = Ranges();
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// Back to its long range (its middle, aloft) from within its short; up to it from within its middle; to
			// its short from beyond.
			float Distance = bAloft ? Bounds[2] : Bounds[3];
			if (Bounds[1] < Of.Gap)
			{
				Distance = Of.Gap < Bounds[2] ? 0.0f : Bounds[1];
			}
			return OrderWalk(Distance, *Engaged, false);
		}
		case ObjectAction::Jump:
			return OrderJump({Parameters.Float(Parameter::JumpAcross) * FacingX, -Parameters.Float(Parameter::JumpUp)});
		case PhoenixRiderAction::Tackle:
		{
			// Past its target by its middle range from beyond its short, else its long range along, at its own height.
			const float Along = Bounds[1] <= Of.Gap ? Of.Gap + Bounds[2] : Bounds[3];
			Point = {Body.Motion.Position[0] + Along * Of.Side, Body.Motion.Position[1]};
			break;
		}
		case PhoenixRiderAction::JumpingWingRoll:
			Point = Of.Centre;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FPhoenixRider::ChooseAloft(const FTargetMeasure& Of)
	{
		using namespace PhoenixRiderAction;
		constexpr int32 Walk = ObjectAction::Walk, Turn = ObjectAction::Turn;
		const auto Bounds = Ranges();
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		if (Of.bBehind)
		{
			if (Of.Gap < Bounds[0] && Of.Height <= Far)
			{
				const int32 Choices[] = {Turn, Wing};
				const int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			return Turn;
		}
		// Rested, it takes flight.
		if (PhoenixWait == 0)
		{
			return Phoenix;
		}
		if (Bounds[1] <= Of.Gap)
		{
			if (Bounds[3] <= Of.Gap)
			{
				const int32 Choices[] = {Walk, TakeWing};
				const int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			if (Limit <= Of.Height)
			{
				const int32 Choices[] = {Walk, RollingFire, Elementals, TakeWing};
				const int32 Weights[] = {0x7FFF, 0x3333, 0x3333, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0x11998);
			}
			const int32 Choices[] = {Tackle, Tornado, RollingFire, Elementals, TakeWing};
			const int32 Weights[] = {0x7FFF, 0x6666, 0x3333, 0x1999, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0x16664);
		}
		if (Of.Height <= Limit)
		{
			if (Of.Height <= Far)
			{
				const int32 Choices[] = {Tackle, Walk, Tornado, Wing, Elementals, TakeWing};
				const int32 Weights[] = {0x7FFF, 0x4CCC, 0x4CCC, 0x4CCC, 0x1999, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0x1CCC8);
			}
			const int32 Choices[] = {Walk, Tackle, Tornado, RollingFire, Elementals, TakeWing};
			const int32 Weights[] = {0x7FFF, 0x6666, 0x4CCC, 0x1999, 0x1999, 0x4CCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0x1B32F);
		}
		const int32 Choices[] = {Walk, RollingFire, Elementals, TakeWing};
		const int32 Weights[] = {0x7FFF, 0x3333, 0x1999, 0x4CCC};
		return Combat::WeightedPick(Random, Choices, Weights, 0x11997);
	}

	int32 FPhoenixRider::ChooseOnGround(const FTargetMeasure& Of)
	{
		using namespace PhoenixRiderAction;
		constexpr int32 Walk = ObjectAction::Walk, Jump = ObjectAction::Jump, Guard = ObjectAction::Guard,
			Turn = ObjectAction::Turn, HopBack = EnemyAction::HopBack;
		const auto Bounds = Ranges();
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		if (Of.bBehind)
		{
			if (Bounds[0] <= Of.Gap || Far < Of.Height)
			{
				if (Of.Gap < Bounds[1])
				{
					const int32 Choices[] = {Turn, HopBack};
					const int32 Weights[] = {0xB332, 0x4CCC};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
				}
				return Turn;
			}
			const int32 Choices[] = {Turn, HopBack, Wing};
			const int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		// Rested, with no volcano standing, within its middle range: its volcanic swing.
		if (Volcano == nullptr && VolcanicWait == 0 && Of.Gap < Bounds[2])
		{
			return VolcanicSwing;
		}
		if (Bounds[0] <= Of.Gap)
		{
			if (Bounds[1] <= Of.Gap)
			{
				if (Bounds[3] <= Of.Gap)
				{
					const int32 Choices[] = {Walk, TakeWing};
					const int32 Weights[] = {0xB332, 0x4CCC};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
				}
				if (Limit <= Of.Height)
				{
					const int32 Choices[] = {Walk, TakeWing};
					const int32 Weights[] = {0x7FFF, 0x6666};
					return Combat::WeightedPick(Random, Choices, Weights, 0xE665);
				}
				if (Far <= Of.Height)
				{
					const int32 Choices[] = {Walk, JumpingWingRoll, TakeWing, RollingFire, TakeWing};
					const int32 Weights[] = {0x4CCC, 0x4CCC, 0x3333, 0x3333, 0x1999};
					return Combat::WeightedPick(Random, Choices, Weights, 0x11997);
				}
				const int32 Choices[] = {Tackle, Walk, TakeWing};
				const int32 Weights[] = {0x6666, 0x4CCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xE665);
			}
			if (Limit <= Of.Height)
			{
				const int32 Choices[] = {HopBack, Guard, TakeWing};
				const int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xE664);
			}
			if (Far <= Of.Height)
			{
				const int32 Choices[] = {JumpingWingRoll, HopBack, Jump, Guard, TakeWing};
				const int32 Weights[] = {0x4CCC, 0x3333, 0x3333, 0x1999, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			const int32 Choices[] = {SwingDown, Thrust, Tackle, HopBack, Jump, Guard};
			const int32 Weights[] = {0x4CCC, 0x4CCC, 0x1999, 0x3333, 0x3333, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0x13330);
		}
		if (Limit <= Of.Height)
		{
			const int32 Choices[] = {HopBack, Guard, TakeWing};
			const int32 Weights[] = {0x4CCC, 0x6666, 0x4CCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		if (Far <= Of.Height)
		{
			const int32 Choices[] = {HopBack, Guard, TakeWing, RollingFire};
			const int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
		}
		const int32 Choices[] = {Wing, Thrust, SwingDown, HopBack, Guard};
		const int32 Weights[] = {0x4CCC, 0x6666, 0x4CCC, 0x3333, 0x1999};
		return Combat::WeightedPick(Random, Choices, Weights, 0x14CCA);
	}

	void FPhoenixRider::ClassAction(uint16 Number)
	{
		using namespace PhoenixRiderAction;
		switch (Number)
		{
		case TakeWing:
			TakeWingStep();
			return;
		case Tackle:
			if (TackleSteps(1))
			{
				EndAction(0);
			}
			return;
		case SwingDown:
			AttackId = SwingDownAttack;
			if (SwingDownSteps(1))
			{
				EndAction(0);
			}
			return;
		case VolcanicSwing:
			VolcanicSwingStep();
			return;
		case Wing:
			AttackId = WingAttack;
			if (AttackSequence(1.0f, 0.0f, 0.5f, 1, bAloft ? 0x5E : 0x20, bAloft ? 0x5F : 0x21, -1, -1, -1, false))
			{
				EndAction(0);
			}
			return;
		case Thrust:
			if (ThrustSteps(1))
			{
				EndAction(0);
			}
			return;
		case RollingFire:
			if (RollingFireSteps(1, Frames(Parameters.Float(Parameter::RollingFireFrames)),
				Frames(Parameters.Float(Parameter::RollingFireInterval))))
			{
				EndAction(0);
			}
			return;
		case JumpingWingRoll:
			JumpingWingRollStep();
			return;
		case Tornado:
			if (CallSteps(1, Frames(Parameters.Float(Parameter::TornadoWait)), false))
			{
				EndAction(0);
			}
			return;
		case Elementals:
			if (CallSteps(1, Frames(Parameters.Float(Parameter::ElementalWait)), true))
			{
				EndAction(0);
			}
			return;
		case Phoenix:
			// Its flight runs out after its time: it comes back in no more.
			if (PhoenixSteps(1, Frames(Parameters.Float(Parameter::PhoenixTime)) < Sequence.Ages()[0]))
			{
				PhoenixWait = static_cast<int32>(Parameters.Float(Parameter::PhoenixRest));
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FPhoenixRider::TakeWingStep()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			Sequence.SetStep(1, bAloft ? 1 : 2);
			return;
		case 1:
			if (AlightSteps(2))
			{
				EndAction(0);
			}
			return;
		case 2:
			// On the ground: it takes wing at once and floats up to its fly height.
			if (Sequence.Steps()[2] != 0)
			{
				return;
			}
			if (Sequence.OnEntry(2, true))
			{
				bAloft = true;
			}
			if (FloatToHeight(Height, 3, 0x42))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FPhoenixRider::AlightSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (FloatToHeight(0.0f, Level + 1, 10000))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x60);
			}
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				bAloft = false;
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FPhoenixRider::TackleSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Aloft, it first rises or sinks toward its target's height, steering there until its pose has played.
			const bool bEntered = Sequence.OnEntry(Level, true);
			if (bEntered && !bAloft)
			{
				Sequence.SetStep(Level, 1);
				return false;
			}
			if (bEntered)
			{
				RisePoint = Body.Motion.Position;
				if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0]))
				{
					RisePoint[1] = Engaged->Body.Motion.Position[1];
				}
				ChangeAnimation(0x48);
			}
			if (bAloft)
			{
				SteerToward(RisePoint, WalkSpeeds(), true, WithinReach(RisePoint, true));
			}
			if (AnimationEnded() || BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			const float OwnY = Body.Motion.Position[1];
			const float Launch = Parameters.Float(bAloft ? Parameter::FlyTackleSpeed : Parameter::TackleSpeed);
			const float Slowing = Parameters.Float(bAloft ? Parameter::FlyTackleSlowing : Parameter::TackleSlowing);
			const int32 WindUpFrames = bAloft ? -1 : static_cast<int32>(Parameters.Float(Parameter::TackleWindUp));
			if (Charge(Launch, 0.0f, 0.0f, Slowing, 1.0f, Level + 1, bAloft ? 0x58 : 0x10, bAloft ? 0x59 : 0x11,
				bAloft ? 0x5A : 0x12, {Point[0], OwnY}, WindUpFrames, TackleAttack, TackleEndAttack, false, false))
			{
				Sequence.SetStep(Level, 2);
			}
			// At full speed near the floor, flames under its front.
			if (Launch <= std::fabs(VelocityX))
			{
				LeaveGroundFire(Parameters.Float(Parameter::TackleFireHeight), ScaledWidth() * FacingX,
					Parameters.Float(Parameter::TackleFireScale), Frames(Parameters.Float(Parameter::TackleFireLeast)),
					Frames(Parameters.Float(Parameter::TackleFireMost)));
			}
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(bAloft ? 0x5B : 0x14);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FPhoenixRider::LeaveGroundFire(float MostHeight, float Ahead, float Scale, uint32 LeastWait, uint32 MostWait)
	{
		if (MostHeight < HeightAboveFloor() || GroundFireWait != 0)
		{
			return;
		}
		const std::array<float, 2> Foot{Body.Motion.Position[0] + Ahead, Body.Ground.Contact.Position[1]};
		LaunchGroundShot(PhoenixRiderShot::GroundFire, Foot, {FacingX, 0.0f}, 0, Scale, Foot[1], 60.0f);
		GroundFireWait = Combat::RandomInt(Random, static_cast<int32>(LeastWait), static_cast<int32>(MostWait));
	}

	bool FPhoenixRider::SwingDownSteps(uint32 Level)
	{
		// Where it strikes the ground, a smash, and a row of waves running its way, each smaller.
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
			{
				const float Step = Parameters.Float(Parameter::WaveStep);
				LaunchGroundShot(PhoenixRiderShot::Smash, *Hand, {FacingX, 0.0f}, 0, Parameters.Float(Parameter::SmashScale),
					(*Hand)[1], Step);
				LaunchGroundRow(PhoenixRiderShot::Wave, *Hand, Parameters.Float(Parameter::WaveApart) * FacingX, Step,
					Parameters.Float(Parameter::WaveScale), -Parameters.Float(Parameter::WaveShrink),
					static_cast<int32>(Parameters.Float(Parameter::WaveCount)), 0,
					static_cast<int32>(Parameters.Float(Parameter::WaveInterval)), 1);
			}
		}
		ObjectFlags[1] |= Object1::Weightless;
		return AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x16, 0x17, -1,
			static_cast<int32>(Parameters.Float(Parameter::SwingDownWindUp)), -1, false);
	}

	void FPhoenixRider::VolcanicSwingStep()
	{
		ObjectFlags[1] |= Object1::Weightless;
		AttackId = VolcanicAttack;
		if (AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x18, 0x19, -1, static_cast<int32>(Parameters.Float(Parameter::VolcanicWindUp)), -1,
			false))
		{
			EndAction(0);
		}
		// Where it strikes, its volcano.
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
			{
				Volcano = LaunchShot(PhoenixRiderShot::Volcano, *Hand, {FacingX, 0.0f});
			}
		}
	}

	bool FPhoenixRider::ThrustSteps(uint32 Level)
	{
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Readying, slowed.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x22);
			}
			AnimationRate = Parameters.Float(Parameter::ThrustReadyRate);
			if (Frames(Parameters.Float(Parameter::ThrustReady)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Held, striking, at least a while and, unless struck, no longer; at most a longer while.
			AttackId = ThrustHoldAttack;
			if (Sequence.Ages()[Level] <= Frames(Parameters.Float(Parameter::ThrustMost))
				&& (Sequence.Ages()[Level] <= Frames(Parameters.Float(Parameter::ThrustLeast))
					|| (Body.Motion.ContactFlags & Contact::Struck) != 0))
			{
				return false;
			}
			Sequence.SetStep(Level, 2);
			return false;
		case 2:
			AttackId = ThrustAttack;
			return AttackSequence(1.0f, Parameters.Float(Parameter::ThrustSpeed), Parameters.Float(Parameter::ThrustSlowing), Level + 1, -1,
				0x23, -1, -1, -1, false);
		default:
			return false;
		}
	}

	bool FPhoenixRider::RollingFireSteps(uint32 Level, uint32 RollFrames, uint32 Interval)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(bAloft ? 0x55 : 0x25);
			}
			if (60u < Sequence.Ages()[Level])
			{
				AttackId = RollingFireAttack;
			}
			if (Frames(Parameters.Float(Parameter::RollingFireWindUp)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			AttackId = RollingFireAttack;
			if (RollFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			// Every so often a homing bolt from its hand, up and out by how far its hand reaches.
			if (Sequence.Ages()[Level] % Interval == 0)
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
				{
					const float Side = SideOf(Body.Motion.Position[0], (*Hand)[0]);
					const float Out = DistanceAcrossTo((*Hand)[0]) / 150.0f;
					LaunchShot(PhoenixRiderShot::Bolt, *Hand, {Out * Side, -1.0f});
				}
			}
			return false;
		}
		case 2:
			return PlayToEnd(Level + 1, bAloft ? 0x56 : 0x26);
		default:
			return false;
		}
	}

	void FPhoenixRider::JumpingWingRollStep()
	{
		AttackId = WingAttack;
		const std::array<float, 2> Speed =
			LeapSpeedTo(Parameters.Float(Parameter::WingRollSpeed), LeapPull, Body.Motion.Position, Point);
		if (JumpAttack(Parameters.Float(Parameter::WingRollRise), 1, MapAnimation(10016), MapAnimation(10017), -1, 0x5F, -1,
			MapAnimation(10019), MapAnimation(10020), Speed, false))
		{
			EndAction(0);
		}
	}

	bool FPhoenixRider::CallSteps(uint32 Level, uint32 HoldFrames, bool bElementals)
	{
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			if (PlayToEnd(Level + 1, 0x47))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x48);
			}
			if (30u < Sequence.Ages()[Level])
			{
				AttackId = CallAttack;
			}
			if (HoldFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				if (!bElementals)
				{
					// A tornado before it.
					LaunchShot(PhoenixRiderShot::Tornado,
						{Body.Motion.Position[0] + ScaledWidth() * FacingX, Body.Motion.Position[1]}, {FacingX, 0.0f});
				}
				else if (Objects != nullptr)
				{
					// Fire elementals in a ring about its centre, turned from a drawn start, just past its width.
					const int32 Count = static_cast<int32>(Parameters.Float(Parameter::ElementalCount));
					const float Start = Combat::RandomBetween(Random, 0.0f, 360.0f);
					const float Reach = ScaledWidth() + 50.0f;
					const std::array<float, 2> Centre = DamageCentre();
					const auto Quarter = GameQuarterSine();
					for (int32 Index = 0; Index < Count; ++Index)
					{
						std::array<float, 2> Way{FacingX, 0.0f};
						Simulation::TurnPoint(Quarter,
							(static_cast<float>(Index) * (360.0f / static_cast<float>(Count)) + Start) * 0.017453292f,
							Way[0], Way[1]);
						const float Length = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
						if (1.1920929e-07f <= Length)
						{
							const float Scale = Reach / Length;
							Way = {Scale * Way[0], Scale * Way[1]};
						}
						else
						{
							Way = {0.0f, 0.0f};
						}
						Objects->Summon(FElemental::Type, 0, *this, {Way[0] + Centre[0], Way[1] + Centre[1]}, FacingX);
					}
				}
			}
			AttackId = CallAttack;
			if (60u < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			return PlayToEnd(Level + 1, 0x49);
		default:
			return false;
		}
	}

	void FPhoenixRider::RainLava(const FRefinedObject& From, std::array<float, 2> About)
	{
		// Drops of lava about a place above, each heading out of the body's way, after a drawn wait, at a drawn start.
		const int32 Count = static_cast<int32>(Parameters.Float(Parameter::PhoenixLavaCount));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float SpreadX = Parameters.Float(Parameter::PhoenixLavaAcross);
			std::array<float, 2> Place = About;
			Place[0] = Combat::RandomBetween(Random, -SpreadX, SpreadX) + Place[0];
			Place[1] = Place[1] + -60.0f;
			Place[1] = Place[1] - Combat::RandomBetween(Random, 0.0f, Parameters.Float(Parameter::PhoenixLavaUp));
			const std::array<float, 2> Way = From.UnitWayTo(Place);
			const int32 Delay =
				Combat::RandomInt(Random, 0, static_cast<int32>(Parameters.Float(Parameter::PhoenixLavaDelay)));
			if (FRefinedShot* Drop = LaunchShot(PhoenixRiderShot::Lava, Place, Way, Delay))
			{
				Drop->SetStartSpeed(Combat::RandomBetween(Random, Drop->Speeds()[0], Drop->Speeds()[1]));
			}
		}
	}

	bool FPhoenixRider::CounterStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			int32 Next = 2;
			if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0]))
			{
				if (DistanceAcross(*Engaged, true) < Ranges()[0]
					&& DistanceDown(*Engaged, true) < Parameters.Float(Parameter::FarHeight))
				{
					constexpr int32 Choices[] = {1, 2, 3};
					constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
					Next = Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
				}
				else
				{
					constexpr int32 Choices[] = {2, 3};
					constexpr int32 Weights[] = {0x9999, 0x6666};
					Next = Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
				}
			}
			Sequence.SetStep(Level, static_cast<uint16>(Next));
			return false;
		}
		case 1:
			AttackId = WingAttack;
			return AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, bAloft ? 0x5E : 0x20, bAloft ? 0x5F : 0x21, -1, -1, -1,
				false);
		case 2:
			AttackId = SwingDownAttack;
			return SwingDownSteps(Level + 1);
		case 3:
			return ThrustSteps(Level + 1);
		default:
			return false;
		}
	}
}
