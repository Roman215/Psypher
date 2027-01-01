#include "Simulation/Enemies/Cauldron.h"

#include "Simulation/Enemies/CauldronParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	using namespace CauldronPartAction;
	namespace Parameter = CauldronParameter;

	namespace
	{
		constexpr float FramesPerSecond = 60.0f;
		constexpr float Still = 0.0f;

		/** A sunken tentacle's poses: under the ground, striking, struck down, gone. */
		constexpr int32 CreepingPose = 4, StrikingPose = 0x86, StruckPose = 0x87, SinkingPose = 0x88;
	}

	// What every part fastened to the body does.

	FCauldronLimb::FCauldronLimb(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FCauldronPart(BodyAnimations, InParameters, InRandom, InVariant)
	{
		bSuppliesStageCollision = true;
	}

	bool FCauldronLimb::RiddenAloft() const
	{
		return Whole != nullptr && Whole->RiddenAloft();
	}

	bool FCauldronLimb::LastStand() const
	{
		return Whole != nullptr && Whole->Stance == FCauldron::EStance::LastStand;
	}

	void FCauldronLimb::ClassFrameFlags()
	{
		// Its tentacles and engines face one way.
		if (FirstTentacle <= Number)
		{
			FacingX = -1.0f;
		}
	}

	void FCauldronLimb::AfterStep()
	{
		Gravity = 0.0f;
		ObjectFlags[0] |= Object::OwnMotion | Object::Rising | Object::NearFallStart | Object::NoPush | Object::TwentyFour
			| Object::PassesFloors;
		if (IsAway())
		{
			ObjectFlags[0] |= Object::Sixteen;
			ObjectFlags[2] |= Object2::Hidden;
		}
		DrawTurn = Angle;
	}

	void FCauldronLimb::ClassAction(uint16 Wanted)
	{
		switch (Wanted)
		{
		case Withdrawn:
			WithdrawnStep();
			break;
		case ComeOut:
			if (0 <= MapAnimation(20012))
			{
				ChangeAnimation(20012);
				if (!AnimationEnded())
				{
					break;
				}
			}
			Request(ObjectAction::Idle);
			break;
		case Blow:
			AttackStep();
			break;
		default:
			break;
		}
	}

	// A tentacle.

	int32 FCauldronTentacle::MapAnimation(int32 Request)
	{
		const int32 Which = Number - FirstTentacle;
		if (LastStand())
		{
			return Request == 10000 || Request == 10030 ? 8 + Which : -1;
		}
		switch (Request)
		{
		case 10000: return 0x13 + Which;
		case 10001:
		case 10021: return 0x1C + Which;
		case 10030: return 8 + Which;
		default: return -1;
		}
	}

	void FCauldronTentacle::ClassSetUp()
	{
		FCauldronLimb::ClassSetUp();
		bKeptIn = true;
		Request(Withdrawn);
	}

	bool FCauldronTentacle::IdleStep(uint32 Level)
	{
		constexpr int32 WhipAttack = 0x93;
		const uint32 Waits = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::TentacleWhips) * FramesPerSecond));
		if (Waits < Sequence.Ages()[Level] && !bNoPlace)
		{
			AttackId = WhipAttack;
		}
		return false;
	}

	bool FCauldronTentacle::DownPhases(uint32 Level)
	{
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(10001);
		}
		if (AnimationEnded())
		{
			Request(HitPoints == 0 ? Withdrawn : ObjectAction::Idle);
		}
		return false;
	}

	void FCauldronTentacle::WithdrawnStep()
	{
		if (Sequence.Steps()[1] != 0 || !Sequence.OnEntry(1, true))
		{
			return;
		}
		ChangeAnimation(10030);
		if (!bKeptIn)
		{
			const std::array<float, 2> Centre = DamageCentre();
			ReleasePhozons(1.0f, 1, 3, &Centre, true);
		}
	}

	// An engine.

	int32 FCauldronEngine::MapAnimation(int32 Request)
	{
		const int32 Which = Number - FirstEngine;
		if (LastStand())
		{
			return Request == 10000 ? 0x9C + Which : -1;
		}
		switch (Request)
		{
		case 10000: return 0x11 + Which;
		case 20013: return 0x2E + Which;
		case 20014: return 0x30 + Which;
		case 20015: return 0x32 + Which;
		default: return -1;
		}
	}

	void FCauldronEngine::ClassFrameFlags()
	{
		FCauldronLimb::ClassFrameFlags();
		ObjectFlags[0] |= Object::Sixteen;
	}

	int32 FCauldronEngine::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::EngineIdle);
	}

	bool FCauldronEngine::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		// One burns ahead of their Cauldron, the other behind it.
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const bool bItsSide = Measure.bBehind != (Number != FirstEngine + 1);
		if (bNoPlace || LastStand() || ChosenAfter != ObjectAction::Idle || !bItsSide || !bMayBurn)
		{
			return false;
		}
		Request(Blow);
		return true;
	}

	void FCauldronEngine::AttackStep()
	{
		constexpr int32 BurningAttack = 0x92;
		if (bNoPlace)
		{
			return;
		}
		AttackId = BurningAttack;
		const bool bEntered = Sequence.OnEntry(1, true);
		const auto LoopsPast = [this](std::size_t Seconds)
		{
			return static_cast<uint32>(static_cast<int32>(Parameters.Float(Seconds) * FramesPerSecond)) <= Sequence.Ages()[1]
				&& BodySprite.MainTrackTurnedBack();
		};
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (bEntered)
			{
				ChangeAnimation(20013);
			}
			if (LoopsPast(Parameter::EngineReadies))
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			if (bEntered)
			{
				ChangeAnimation(20014);
			}
			if (LoopsPast(Parameter::EngineBurns))
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (bEntered)
			{
				ChangeAnimation(20015);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	// An arm.

	FCauldronArm::FCauldronArm(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FCauldronLimb(BodyAnimations, InParameters, InRandom, InVariant)
	{
		bNotOut = true;
	}

	int32 FCauldronArm::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return 4 + Turn;
		case 10001:
		case 10021: return 0x7C + Turn;
		case 10002:
		case 10062: return 0x5C + Turn;
		case 10028:
		case 10030: return 0x80;
		case 10063:
		case 20012: return 0x81 + Turn;
		case 20013: return 0x61 + 2 * Turn + Round;
		case 20014: return 0x6A + 2 * Turn + Round;
		case 20015: return 0x73 + 2 * Turn + Round;
		default: return -1;
		}
	}

	bool FCauldronArm::DownPhases(uint32 Level)
	{
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			if (HitPoints == 0)
			{
				Request(Withdrawn);
				return false;
			}
			ChangeAnimation(10001);
		}
		if (AnimationEnded())
		{
			Request(ObjectAction::Idle);
		}
		return false;
	}

	void FCauldronArm::WithdrawnStep()
	{
		if (Sequence.Steps()[1] == 0 && Sequence.OnEntry(1, true))
		{
			ChangeAnimation(10030);
		}
	}

	bool FCauldronArm::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		Request(MeasureTarget(*Target).bBehind ? ObjectAction::Turn : Blow);
		return true;
	}

	void FCauldronArm::AttackStep()
	{
		constexpr int32 FirstBlow = 0x8E;
		const bool bEntered = Sequence.OnEntry(1, true);
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (bEntered)
			{
				ChangeAnimation(20013);
			}
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::ArmReadies))) <= Sequence.Ages()[1]
				&& BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			if (bEntered)
			{
				ChangeAnimation(20014);
			}
			AttackId = FirstBlow + Turn;
			if (AnimationEnded() || BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (bEntered)
			{
				ChangeAnimation(20015);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	// A tentacle under the ground.

	int32 FSunkenTentacle::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return CreepingPose;
		case 10001:
		case 10021: return StruckPose;
		case 10030: return SinkingPose;
		default: return -1;
		}
	}

	void FSunkenTentacle::AfterStep()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush | Object::NearFallStart | Object::PassesMovingFloors;
	}

	void FSunkenTentacle::Idle()
	{
		constexpr float Aside = 300.0f, NoTargetAt = 500.0f;
		constexpr int32 BurstingEffect = 0x102;
		constexpr int32 RisingAttack = 0x8C, StandingAttack = 0x8D;
		constexpr uint32 RisingFrames = 0x20, StandingFrames = 300;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				Goal = Engaged->Body.Motion.Position[0];
			}
			else
			{
				// Without a target it makes for one end of the stage's middle.
				const float Drawn = static_cast<float>(Random.Next() & 1u) + Body.Motion.Position[0];
				Goal = Drawn != 0.0f ? NoTargetAt : -NoTargetAt;
			}
			if (Moves < 2)
			{
				Goal += (Random.Next() & 1u) != 0 ? Aside : -Aside;
			}
			Sequence.SetStep(1, 2);
			break;
		case 2:
			if (CreepStep())
			{
				Moves = 0;
				Sequence.SetStep(1, 3);
			}
			break;
		case 3:
			if (Sequence.OnEntry(1, true))
			{
				RaiseCommonEffect(BurstingEffect);
			}
			ObjectFlags[2] |= Object2::Hidden;
			ObjectFlags[0] |= Object::Sixteen;
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SunkenWait))) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 4);
			}
			break;
		case 4:
			if (Sequence.OnEntry(1, true))
			{
				SetVelocity({Still, Still});
				ChangeAnimation(StrikingPose);
			}
			AttackId = Sequence.Ages()[1] < RisingFrames ? RisingAttack : StandingAttack;
			if (StandingFrames <= Sequence.Ages()[1] && BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(1, 6);
			}
			break;
		case 6:
			ObjectFlags[0] |= Object::Sixteen;
			ChangeAnimation(SinkingPose);
			if (AnimationEnded())
			{
				Moves = 0;
				Sequence.SetStep(1, 0);
			}
			break;
		default:
			break;
		}
	}

	bool FSunkenTentacle::CreepStep()
	{
		constexpr int32 TrailEffect = 0x85;
		constexpr float Near = 30.0f, Apart = 100.0f;
		ObjectFlags[2] |= Object2::Hidden;
		ObjectFlags[0] |= Object::Sixteen;
		if (Sequence.Repeats() == 0 && Sequence.Ages()[1] % 8 == 0)
		{
			if (FStageEffect* Trail = RaiseOwnEffect(TrailEffect))
			{
				Trail->Layer = 3;
				Trail->Depth = BodySprite.Depth;
			}
		}
		ChangeAnimation(CreepingPose);
		const float Own = Body.Motion.Position[0];
		Goal = NearerX(Own, Goal);
		const float Push = Parameters.Float(Parameter::SunkenGain), Most = Parameters.Float(Parameter::SunkenSpeed);
		if (Own < Goal)
		{
			VelocityX += Push;
		}
		else if (Goal < Own)
		{
			VelocityX -= Push;
		}
		VelocityX = std::clamp(VelocityX, -Most, Most);
		if (Near < DistanceAcrossTo(Goal))
		{
			return false;
		}
		if (Moves < 2)
		{
			Sequence.SetStep(1, 0);
			++Moves;
			return false;
		}
		// The two of them do not strike at one place.
		const bool bCrowded = Whole != nullptr && std::any_of(Whole->Sunken.begin(), Whole->Sunken.end(),
			[this](const FSunkenTentacle* Other)
			{
				return Other != nullptr && Other != this && DistanceAcross(*Other, false) < Apart;
			});
		if (bCrowded)
		{
			Goal += (Random.Next() & 1u) != 0 ? Apart : -Apart;
			return false;
		}
		return true;
	}

	void FSunkenTentacle::SinkStep(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush | Object::Sixteen | Object::OwnMotion;
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 0)
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({Still, Still});
				if (BodySprite.Animation == StruckPose)
				{
					Sequence.SetStep(Level, 1);
					return;
				}
				ChangeAnimation(StruckPose);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
		}
		else if (Step == 1)
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(SinkingPose);
			}
			if (AnimationEnded())
			{
				const std::array<float, 2> Centre = DamageCentre();
				ReleasePhozons(1.0f, 0, 1, &Centre, true);
				EndTask();
			}
		}
	}
}
