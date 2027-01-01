#include "Simulation/Enemies/Ooze.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/DownKinds.h"
#include "Simulation/Enemies/KingOoze.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0xA82;
			constexpr std::size_t MoveSpeed = 0xA83, MoveGain = 0xA84, MoveSlowing = 0xA85;
			constexpr std::size_t DashSpeed = 0xA86, DashGain = 0xA87, DashSlowing = 0xA88;
			constexpr std::size_t CatchSpeed = 0xA89, HoldFrames = 0xA8A;
			constexpr std::size_t RangeNearest = 0xA8B, RangeShort = 0xA8C, RangeMiddle = 0xA8D, RangeLong = 0xA8E;
			constexpr std::size_t FarHeight = 0xA8F;
			constexpr std::size_t AbsorbedSlowing = 0xA96, AbsorbedWalk = 0xA97, AbsorbedRun = 0xA98;
			constexpr std::size_t RushSlowing = 0xA99, RushWalk = 0xA9A, RushRun = 0xA9B;
			constexpr std::size_t SplashLeastX = 0xA91, SplashMostX = 0xA92, SplashLeastY = 0xA93, SplashMostY = 0xA94;
		}

		/** Its poses by the request each answers. */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 2}, {10001, 0xC}, {10004, 2}, {10009, 2}, {10012, 5}, {10013, 4}, {10014, 6}, {10015, 7},
			{10021, 0x10}, {10022, 0x11}, {10023, 0x12}, {10028, 0x13}, {10029, 0xF}, {10049, 0xA}, {10050, 0x24},
			{10058, 0x26}, {10059, 0x27}, {10060, 0x28}, {10061, 0x24}, {10062, 3}, {10063, 1},
		};

		/** Its lunge's strike and its hold's. */
		constexpr int32 CatchAttack = 0x439, HoldAttack = 0x43A;
		/** Holding, it keeps the body where it stands (inside itself), not at a hand. */
	}

	FOoze::FOoze(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FOoze::MapAnimation(int32 Request)
	{
		// Coming into its king, it runs on in its lunge's pose.
		if (Action() == OozeAction::Absorbed && (Request == 10005 || Request == 10015))
		{
			return 8;
		}
		// Its lying pose by the pose it went down in.
		if (Request == 10030)
		{
			return BodySprite.Animation == 9 ? 0xB : 0xD;
		}
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return Pose.Animation;
			}
		}
		return -1;
	}

	std::array<float, 4> FOoze::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	int32 FOoze::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleFrames));
	}

	FMoveSpeeds FOoze::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	FMoveSpeeds FOoze::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashGain),
			Parameters.Float(Parameter::DashSlowing)};
	}

	void FOoze::ClassBeforeStep()
	{
		// Nothing pushes it.
		ObjectFlags[0] |= Object::NoPush;
	}

	void FOoze::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		if (bPoured && !PouredNumber && Objects != nullptr)
		{
			PouredNumber = Objects->CountPouredOoze();
		}
		if (Variant != Splashed)
		{
			return;
		}
		// Thrown down backward as it comes in, splashing on a little further by two draws.
		KnockDown(-FacingX, 1, nullptr);
		const float Way = 0.0f <= VelocityX ? 1.0f : -1.0f;
		const float Across = Combat::RandomBetween(Random, Parameters.Float(Parameter::SplashLeastX),
			Parameters.Float(Parameter::SplashMostX));
		VelocityX = Across * Way + VelocityX;
		const float Up = Combat::RandomBetween(Random, Parameters.Float(Parameter::SplashLeastY),
			Parameters.Float(Parameter::SplashMostY));
		Body.Ground.VerticalVelocity = Up + Body.Ground.VerticalVelocity;
	}

	void FOoze::AfterStep()
	{
		// Poured out by a potion, it falls once this many more have been.
		constexpr uint32 MostNewer = 7;
		if (PouredNumber && Objects != nullptr && (HitPoints != 0 || Action() != ObjectAction::Death)
			&& MostNewer < Objects->PouredOozes() - *PouredNumber)
		{
			TakeFinalBlow();
		}
	}

	void FOoze::CallInto(FKingOoze& Into)
	{
		if (Called == ECall::None)
		{
			Called = ECall::IntoKing;
			King = &Into;
		}
	}

	void FOoze::SendToRush()
	{
		if (Called == ECall::None)
		{
			bMoveArrived = true;
			Called = ECall::ToRush;
		}
	}

	void FOoze::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		if (static_cast<const FRefinedObject*>(King) == &Gone)
		{
			King = nullptr;
		}
	}

	bool FOoze::IdleStep(uint32 /*Level*/)
	{
		// Called, it waits no longer.
		if (Called != ECall::None)
		{
			IdleFrames = 0;
		}
		return true;
	}

	bool FOoze::WalkStep(uint32 Level)
	{
		// Called into its king, it walks no further.
		if (Action() != OozeAction::Absorbed && Called == ECall::IntoKing)
		{
			bMoveArrived = true;
		}
		return FRefinedEnemy::WalkStep(Level);
	}

	bool FOoze::ChooseWaiting()
	{
		// Waiting, it goes only where it is called (its target ahead of it).
		if (Target == nullptr || !Target->CanBeTargeted() || Called == ECall::None || MeasureTarget(*Target).bBehind)
		{
			return false;
		}
		Request(std::exchange(Called, ECall::None) == ECall::ToRush ? OozeAction::Rush : OozeAction::Absorbed);
		return true;
	}

	bool FOoze::ChooseHeldBack()
	{
		return ChooseWaiting() || HoldBack();
	}

	bool FOoze::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		if (!Measure.bBehind && Called != ECall::None)
		{
			Request(std::exchange(Called, ECall::None) == ECall::ToRush ? OozeAction::Rush : OozeAction::Absorbed);
			return true;
		}
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight);
		// Behind it, it turns; within its short range and below its far height, it lunges; else it creeps up (or, near
		// but too far below or above, back to between its middle and long ranges).
		int32 Chosen = ObjectAction::Walk;
		if (Measure.bBehind)
		{
			Chosen = ObjectAction::Turn;
		}
		else if (Measure.Gap < Short && Measure.Height < Far)
		{
			Chosen = OozeAction::Catch;
		}
		if (Chosen == ObjectAction::Walk)
		{
			const float Distance = Measure.Gap <= Short ? Combat::RandomBetween(Random, Middle, Long) : 0.0f;
			return OrderWalk(Distance, *Target, true);
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FOoze::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case OozeAction::Catch:
			if (CatchStep(1))
			{
				EndAction(0);
			}
			break;
		case OozeAction::Absorbed:
			AbsorbedSteps();
			break;
		case OozeAction::Rush:
			RushSteps();
			break;
		default:
			break;
		}
	}

	void FOoze::AbsorbedSteps()
	{
		if (King == nullptr)
		{
			EndAction(0);
			return;
		}
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			// A run to its king while that stands open for it.
			if (Sequence.OnEntry(1, true))
			{
				FMoveOrder Order;
				Order.Target = King;
				Order.RunFrom = 0.0f;
				Order.FrameLimit = 3600;
				Order.Walk.Speed = Parameters.Float(Parameter::AbsorbedWalk);
				Order.Run.Speed = Parameters.Float(Parameter::AbsorbedRun);
				Order.Walk.Deceleration = Order.Run.Deceleration = Parameters.Float(Parameter::AbsorbedSlowing);
				Order.Flags = FMoveOrder::Exact | FMoveOrder::NeverStepsBack;
				if (!SetUpMove(Order))
				{
					Sequence.SetStep(1, 2);
					return;
				}
			}
			const bool bOpen = King->Action() == KingOozeAction::Absorb;
			if (!bOpen)
			{
				bMoveArrived = true;
			}
			ObjectFlags[0] |= Object::NoPush;
			if (!WalkStep(2))
			{
				return;
			}
			if (bOpen)
			{
				Sequence.SetStep(1, 1);
			}
			else
			{
				EndAction(0);
			}
			return;
		}
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(8);
				DrawRank = King->CurrentDrawRank();
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 2);
			}
			return;
		case 2:
			// Gone into it, with a splash.
			if (Sequence.OnEntry(1, true))
			{
				King->TakeIn();
				ChangeAnimation(10000);
				RaiseOwnEffect(0x29);
				Vanish();
			}
			return;
		default:
			return;
		}
	}

	void FOoze::RushSteps()
	{
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			FMoveOrder Order;
			Order.Target = Engaged;
			Order.RunFrom = 0.0f;
			Order.FrameLimit = 480;
			Order.Walk.Speed = Parameters.Float(Parameter::RushWalk);
			Order.Run.Speed = Parameters.Float(Parameter::RushRun);
			Order.Walk.Deceleration = Order.Run.Deceleration = Parameters.Float(Parameter::RushSlowing);
			Order.Flags = FMoveOrder::NeverStepsBack;
			if (!SetUpMove(Order))
			{
				EndAction(0);
				return;
			}
		}
		if (WalkStep(2))
		{
			EndAction(0);
		}
	}

	bool FOoze::CatchStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(8);
				VelocityX = Parameters.Float(Parameter::CatchSpeed) * FacingX;
			}
			AttackId = CatchAttack;
			Drag = 0.0f;
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FOoze::HoldStep(uint32 Level)
	{
		ObjectFlags[2] |= Object2::HoldsAtPlace;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// It holds the body inside itself, striking it, for its hold's frames; then spits it out downed.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(9);
			}
			ObjectFlags[2] |= Object2::HoldsStill;
			AttackId = HoldAttack;
			if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::HoldFrames))) < Sequence.Ages()[Level])
			{
				ReleaseHeld(0.0f, DownKinds::Launch(Parameters, 1));
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FOoze::Felled()
	{
		// Felled, it lets go of what it holds, downed.
		ReleaseHeld(0.0f, DownKinds::Launch(Parameters, 1));
	}
}
