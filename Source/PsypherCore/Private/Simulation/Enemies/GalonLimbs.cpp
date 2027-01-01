#include "Simulation/Enemies/Galon.h"

#include "Simulation/Enemies/GalonParameters.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = GalonParameter;

	namespace
	{
		/** The one action of what its necks end in, and the poses its turns play. */
		constexpr uint16 Underground = 100;
		constexpr int32 RisePose = 20012, HeldPose = 20013, TurnPose = 20014, StillPose = 20015, SinkPose = 20016;
		constexpr int32 StrikePose = RisePose, GoPose = HeldPose;
	}

	FGalonLimb::FGalonLimb(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FGalonPart(BodyAnimations, InParameters, InRandom, InVariant)
	{
		bSuppliesStageCollision = true;
		bScoresNothing = true;
		bKeepsColoursFallen = true;
	}

	void FGalonLimb::ClassFrameFlags()
	{
		FGalonPart::ClassFrameFlags();
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		ObjectFlags[0] &= ~Object::Twenty;
		if (HitPoints != 0 && Action() != ObjectAction::Death && Beast != nullptr && Beast->Action() != GalonAction::Necks)
		{
			Depart();
		}
		// A strike of hers never ends it.
		ObjectFlags[0] |= Object::Twenty;
	}

	void FGalonLimb::AfterHit(FHitRecord& Hit)
	{
		FGalonPart::AfterHit(Hit);
		FGalonHead* Own = Beast != nullptr && 0 <= HeadNumber && HeadNumber < HeadCount
			? Beast->Heads[static_cast<std::size_t>(HeadNumber)] : nullptr;
		if (Own == nullptr || Own->HitPoints == 0 || bDeparted)
		{
			return;
		}
		const float Share = Parameters.Float(Parameter::LimbDamage) * static_cast<float>(Hit.Damage);
		const int32 Hurt = std::min(Own->HitPoints - 1, Simulation::TruncateToInt32(Share));
		if (0 < Hurt)
		{
			Own->ObjectFlags[0] |= Object::Twenty;
			Own->ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
			Own->TakeStatusHurt(Hurt, Hit.Attack);
		}
	}

	void FGalonLimb::FlashBegun(bool bBlinking)
	{
		if (Beast != nullptr)
		{
			PassFlash(*Beast, bBlinking, false);
		}
	}

	// A chain, or a screw.

	void FGalonChain::Forget(const FRefinedObject& Gone)
	{
		FGalonLimb::Forget(Gone);
		if (static_cast<const FRefinedObject*>(Next) == &Gone)
		{
			Next = nullptr;
		}
	}

	int32 FGalonChain::MapAnimation(int32 Request)
	{
		constexpr std::array<std::array<int32, 3>, 5> Poses{{{0x2C, 0x32, 0x33}, {0x2D, 0x34, 0x35}, {0x2E, 0x36, 0x37},
			{0x2F, 0x38, 0x39}, {0x30, 0x3A, 0x3B}}};
		return RisePose <= Request && Request <= SinkPose
			? Poses[static_cast<std::size_t>(Request - RisePose)][static_cast<std::size_t>(Variant - ChainVariant)] : -1;
	}

	void FGalonChain::ClassSetUp()
	{
		FGalonLimb::ClassSetUp();
		if (Variant == FirstScrewVariant)
		{
			constexpr int32 BeforeAll = 8;
			DrawRank = BeforeAll;
		}
		Request(Underground);
	}

	void FGalonChain::AfterStep()
	{
		if (Maker != nullptr && Maker->ObjectType == Type && ChainVariant <= Maker->Variant
			&& Maker->Variant <= SecondScrewVariant)
		{
			Told = static_cast<const FGalonChain*>(Maker)->Told;
		}
	}

	void FGalonChain::FlashBegun(bool bBlinking)
	{
		FGalonLimb::FlashBegun(bBlinking);
		if (Next != nullptr)
		{
			PassFlash(*Next, bBlinking, false);
		}
	}

	bool FGalonChain::NextAt(uint16 Step) const
	{
		return Next != nullptr && Next->Action() == Underground && Next->Sequence.Steps()[1] == Step;
	}

	void FGalonChain::RaiseNext()
	{
		// The game gives its place down as that across; the floor sets it.
		const float X = Row.Apart * FacingX + Body.Motion.Position[0];
		Next = Objects != nullptr ? static_cast<FGalonChain*>(Objects->MakeActor(Type, Variant, *this, {X, X}, FacingX))
			: nullptr;
		if (Next != nullptr)
		{
			Next->Beast = Beast;
			Next->HeadNumber = HeadNumber;
			Next->Row = Row;
			--Next->Row.Follow;
		}
	}

	void FGalonChain::ClassAction(uint16 Number)
	{
		if (Number != Underground)
		{
			return;
		}
		constexpr uint32 Level = 1;
		AttackId = Row.Attack;
		const uint32 Age = Sequence.Ages()[Level];
		const auto Play = [this](int32 Pose)
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Pose);
			}
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			Play(RisePose);
			if (Row.Wait <= Age)
			{
				if (0 < Row.Follow)
				{
					RaiseNext();
				}
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			// The row stops from its far end on.
			if (Told != ETold::Turn && !NextAt(0) && !NextAt(1) && !NextAt(3))
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			Play(HeldPose);
			if (Told == ETold::Turn)
			{
				Sequence.SetStep(Level, 3);
			}
			else if (Told != ETold::Hold && (Next == nullptr || NextAt(4)))
			{
				Sequence.SetStep(Level, 4);
			}
			break;
		case 3:
			Play(TurnPose);
			if (Told == ETold::Hold)
			{
				Sequence.SetStep(Level, 2);
			}
			else if (Told != ETold::Turn && !NextAt(4))
			{
				Sequence.SetStep(Level, 4);
			}
			break;
		case 4:
			Play(StillPose);
			ObjectFlags[0] |= Object::Sixteen;
			if (Told == ETold::Sink && (Next == nullptr || Next->bDone))
			{
				Sequence.SetStep(Level, 5);
			}
			break;
		case 5:
			Play(SinkPose);
			ObjectFlags[0] |= Object::Sixteen;
			if (Row.Sink <= Age)
			{
				bDone = true;
				Sequence.SetStep(Level, 6);
			}
			break;
		case 6:
			ObjectFlags[0] |= Object::Sixteen;
			if (AnimationEnded())
			{
				Depart();
			}
			break;
		default:
			break;
		}
	}

	// The drill.

	void FGalonDrill::Forget(const FRefinedObject& Gone)
	{
		FGalonLimb::Forget(Gone);
		if (static_cast<const FRefinedObject*>(Glow) == &Gone)
		{
			Glow = nullptr;
		}
	}

	int32 FGalonDrill::MapAnimation(int32 Request)
	{
		constexpr std::array<int32, 3> Strikes{0x3E, 0x40, 0x42}, Goes{0x3F, 0x41, 0x41};
		const auto Index = static_cast<std::size_t>(Size());
		return Request == StrikePose ? Strikes[Index] : Request == GoPose ? Goes[Index] : -1;
	}

	void FGalonDrill::ClassSetUp()
	{
		FGalonLimb::ClassSetUp();
		SetSpriteCount(2);
		Request(Underground);
	}

	void FGalonDrill::TaskEnding()
	{
		if (Glow != nullptr)
		{
			Glow->Vanish();
		}
		FGalonLimb::TaskEnding();
	}

	void FGalonDrill::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == GalonShot::DrillGlow)
		{
			Look.Animations = &Animations;
			Look.Poses[3] = 0x43;
		}
	}

	void FGalonDrill::ClassAction(uint16 Number)
	{
		if (Number != Underground)
		{
			return;
		}
		constexpr uint32 Level = 1;
		constexpr int32 ShowingPose = 0x3D, SmallestAttack = 0x1FD, Largest = LargeDrillVariant - SmallDrillVariant;
		const bool bEntered = Sequence.OnEntry(Level, true);
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (bEntered)
			{
				ChangeAnimation(ShowingPose);
			}
			if (CommandWindowOpen() && static_cast<uint32>(Parameters.Int(Parameter::DrillShows)) <= Age
				&& BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			if (bEntered)
			{
				ChangeAnimation(StrikePose);
				if (Size() == Largest)
				{
					Glow = LaunchShot(GalonShot::DrillGlow, Body.Motion.Position, {FacingX, 0.0f});
				}
			}
			if (static_cast<uint32>(Parameters.Int(Parameter::DrillFrames)) <= Age)
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (bEntered)
			{
				ChangeAnimation(GoPose);
				if (Glow != nullptr)
				{
					Glow->Vanish();
				}
			}
			ObjectFlags[0] |= Object::Sixteen;
			if (AnimationEnded())
			{
				Depart();
			}
			return;
		default:
			break;
		}
		AttackId = SmallestAttack + Size();
	}
}
