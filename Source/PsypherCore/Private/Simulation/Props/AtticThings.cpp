#include "Simulation/Props/AtticThings.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Player/Alice.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Simulation/Story/GameSave.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t CatAcceleration = 0x63F, CatDeceleration = 0x640, CatSpeed = 0x641, CatArrives = 0x642,
				BookFriction = 0x645, BookSlide = 0x646;
		}

		/** A book at rest once it has been taken up, as it first appears, and lit before; three for each. */
		constexpr int32 BookAtRest = 0x72, BookAppearing = 0x73, BookLit = 0x74, BookLooks = 3;
		/** It has slid to its place. */
		constexpr float SlideEnds = 0.5f;

		namespace CatAction
		{
			constexpr uint16 Nuzzle = 100, KeepStill = 101;
		}
		namespace CatPose
		{
			constexpr int32 Lick = 0x2E, Yawn = 0x2F, Nuzzle = 0x30, CurlUp = 0x31, Shadow = 0x38;
		}
		/** How long it stays curled up, and still after she has reached for it. */
		constexpr uint32 CurledUp = 601;
		constexpr int32 StillFor = 101;
		/** How near it keeps to the attic's sides. */
		constexpr float FromSides = 50.0f;
		/** Where she must stand for it to rub against her. */
		constexpr float NuzzleNearest = 15.0f, NuzzleFarthest = 60.0f;
		constexpr int32 ShadowLayer = 1;
	}

	FAtticBook::FAtticBook(const FSpriteAnimationSet& InAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InNumber)
		: FRefinedObject(InAnimations, InParameters, InRandom), Number(InNumber)
	{
		ObjectType = Type;
		Variant = Kind;
		Group = 2;
	}

	void FAtticBook::Lay(std::array<float, 2> Place, float Way)
	{
		Body.Motion.Position = Place;
		FacingX = Way;
	}

	void FAtticBook::SlideTo(std::array<float, 2> Place)
	{
		SlidesTo = Place;
		bSlides = true;
	}

	int32 FAtticBook::RemapPose(int32 Index) const
	{
		return BookAtRest <= Index && Index < BookAtRest + BookLooks ? Number * BookLooks + Index : Index;
	}

	void FAtticBook::EndAction(int32) { Request(ObjectAction::Idle); }

	void FAtticBook::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				Step();
			}
			if (Phase == ESequencePhase::After)
			{
				if (bInHand)
				{
					ObjectFlags[2] |= Object2::Hidden;
				}
				Drag = Parameters.Float(Parameter::BookFriction);
				Slide();
			}
			return true;
		});
	}

	void FAtticBook::Step()
	{
		switch (Action())
		{
		case ObjectAction::Entrance:
			if (Sequence.Steps()[1] == 0)
			{
				Appear();
				Sequence.SetStep(1, 1);
				return;
			}
			AppearAction();
			return;
		case ObjectAction::Readied: EndAction(0); return;
		case ObjectAction::Idle: Rest(); return;
		default: return;
		}
	}

	void FAtticBook::AppearAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			auto& Flags = Objects->Fixtures->Progress().PrefixFlags;
			const std::size_t Seen = GameFlag::BookSeen + static_cast<std::size_t>(Number);
			if (Flags.test(Seen))
			{
				Request(ObjectAction::Readied);
				return;
			}
			Flags.set(Seen);
			ChangeAnimation(BookAppearing);
		}
		if (AnimationEnded())
		{
			Request(ObjectAction::Readied);
		}
	}

	void FAtticBook::Rest()
	{
		const bool bTaken = Objects->Fixtures->Progress().PrefixFlags.test(GameFlag::BookPickedUp + static_cast<std::size_t>(Number));
		ChangeAnimation(bTaken ? BookAtRest : BookLit);
	}

	void FAtticBook::Slide()
	{
		if (!bSlides)
		{
			return;
		}
		std::array<float, 2>& Own = Body.Motion.Position;
		const float Share = Parameters.Float(Parameter::BookSlide);
		for (std::size_t Axis = 0; Axis < 2; ++Axis)
		{
			Own[Axis] = Share * (SlidesTo[Axis] - Own[Axis]) + Own[Axis];
		}
		if (StagePlaces::Distance(Own, SlidesTo, StagePlaces::EMeasure::Straight) < SlideEnds)
		{
			Own = SlidesTo;
			bSlides = false;
		}
	}

	FAtticCat::FAtticCat(const FSpriteAnimationSet& InAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, FAlice& InMistress)
		: FRefinedObject(InAnimations, InParameters, InRandom), Mistress(&InMistress)
	{
		ObjectType = Type;
		Variant = Kind;
		Group = 1;
		SetSpriteCount(2);
	}

	void FAtticCat::Forget(const FRefinedObject& Gone)
	{
		FRefinedObject::Forget(Gone);
		if (static_cast<const FRefinedObject*>(Mistress) == &Gone)
		{
			Mistress = nullptr;
		}
	}

	void FAtticCat::Lay(std::array<float, 2> Place, float Way)
	{
		Body.Motion.Position = Place;
		FacingX = Way;
	}

	bool FAtticCat::BeginsToNuzzle() const
	{
		constexpr float Begins = 5.0f;
		return Action() == CatAction::Nuzzle && BodySprite.Time < Begins;
	}

	int32 FAtticCat::MapAnimation(int32 Request)
	{
		constexpr int32 Poses[] = {0x2D, -1, 0x36, 0x32, 0x33, 0x34, 0x34};
		const uint32 Index = static_cast<uint32>(Request - 10000);
		return Index < std::size(Poses) ? Poses[Index] : -1;
	}

	FMoveSpeeds FAtticCat::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::CatSpeed), Parameters.Float(Parameter::CatAcceleration),
			Parameters.Float(Parameter::CatDeceleration)};
	}

	float FAtticCat::MoveWidth() const { return Parameters.Float(Parameter::CatArrives); }

	void FAtticCat::ClassSetUp() { SetRefinedSpritePose(ExtraSprites.front(), CatPose::Shadow, 0.0f, nullptr); }

	void FAtticCat::SyncSprites()
	{
		FRefinedObject::SyncSprites();
		ExtraSprites.front().Priority = ShadowLayer;
	}

	bool FAtticCat::MistressBeforeIt() const
	{
		if (Mistress == nullptr || Action() == CatAction::Nuzzle || Mistress->Action() != ObjectAction::Idle || NotFacing(Mistress))
		{
			return false;
		}
		const float Away = DistanceTo(*Mistress);
		return NuzzleNearest <= Away && Away <= NuzzleFarthest;
	}

	bool FAtticCat::IsTaken() const { return Mistress != nullptr && Mistress->TakesCat(); }

	int32 FAtticCat::SomeSeconds(uint32 Count)
	{
		constexpr int32 Second = 60;
		return (static_cast<int32>(Random.Next() % Count) + 2) * Second;
	}

	void FAtticCat::EndAction(int32)
	{
		if (Action() != CatAction::KeepStill && Mistress != nullptr && Mistress->ReachesForCat())
		{
			Request(ObjectAction::Idle);
			IdleFrames = StillFor;
			return;
		}
		constexpr int32 ToHer = 0, Anywhere = 1, Waits = 2;
		static constexpr int32 Choices[] = {ToHer, Anywhere, Waits};
		static constexpr int32 Weights[] = {0x4CCC, 0x5999, 0x5999};
		const int32 Choice = Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		constexpr uint32 NuzzlesInTen = 30;
		if (Random.Next() % 100 < NuzzlesInTen && MistressBeforeIt())
		{
			Request(CatAction::Nuzzle);
			return;
		}
		if (Choice == Waits || Mistress == nullptr)
		{
			Request(ObjectAction::Idle);
			IdleFrames = SomeSeconds(9);
			return;
		}
		FMoveOrder Order;
		Order.Flags = FMoveOrder::NeverRuns | FMoveOrder::NeverStepsBack | FMoveOrder::Exact;
		if (Choice == Anywhere)
		{
			const FStageCameraBounds& Bounds = Objects->Stage().Bounds;
			Order.bFollows = false;
			Order.Point = {Combat::RandomBetween(Random, Bounds.Left + FromSides, Bounds.Right - FromSides), Body.Motion.Position[1]};
		}
		else
		{
			// Once she is no longer before it, it goes no further.
			Order.Target = Mistress;
			Order.Flags |= FMoveOrder::KeepsFacing;
		}
		StartMove(Order);
	}

	void FAtticCat::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Before)
			{
				ObjectFlags[0] |= Object::NoPush;
			}
			if (Phase == ESequencePhase::Step)
			{
				Step();
			}
			if (Phase == ESequencePhase::After)
			{
				if (bInHand)
				{
					ObjectFlags[2] |= Object2::Hidden;
				}
				if (IsTaken() && ObjectAction::Entrance < Action() && Action() != CatAction::KeepStill)
				{
					if (Action() == ObjectAction::Walk)
					{
						// It stops where it is before it keeps still.
						Move.FrameLimit = 0;
						SetVelocity({0.0f, 0.0f});
						SkipToMarker();
					}
					else
					{
						Request(CatAction::KeepStill);
					}
				}
			}
			return true;
		});
	}

	void FAtticCat::Step()
	{
		switch (Action())
		{
		case ObjectAction::Entrance:
			if (Sequence.Steps()[1] == 0)
			{
				Appear();
				Sequence.SetStep(1, 1);
				return;
			}
			Request(ObjectAction::Idle);
			IdleFrames = SomeSeconds(3);
			return;
		case ObjectAction::Idle: IdleAction(); return;
		case ObjectAction::Walk:
			if (WalkStep(1))
			{
				EndAction(0);
			}
			return;
		case CatAction::Nuzzle: Nuzzle(); return;
		case CatAction::KeepStill: KeepStill(); return;
		default: return;
		}
	}

	bool FAtticCat::IdleStep(uint32 Level)
	{
		constexpr uint16 Sits = 0, Licks = 1, Yawns = 2, CurlsUp = 3;
		switch (Sequence.Steps()[Level])
		{
		case Sits:
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10000);
				DozeFrames = SomeSeconds(9);
			}
			if (Sequence.Ages()[Level] < static_cast<uint32>(DozeFrames))
			{
				return true;
			}
			constexpr uint32 NuzzlesInHundred = 20;
			if (Random.Next() % 100 < NuzzlesInHundred && MistressBeforeIt())
			{
				Request(CatAction::Nuzzle);
				return true;
			}
			static constexpr int32 Choices[] = {Licks, Yawns, CurlsUp};
			static constexpr int32 Weights[] = {0x547A, 0x547A, 0x5709};
			Sequence.SetStep(Level, static_cast<uint16>(Combat::WeightedPick(Random, Choices, Weights, 0xFFFD)));
			return true;
		}
		case Licks:
		case Yawns:
			ChangeAnimation(Sequence.Steps()[Level] == Licks ? CatPose::Lick : CatPose::Yawn);
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, Sits);
			}
			return false;
		case CurlsUp:
			if (Sequence.Steps()[Level + 1] == 0)
			{
				if (Sequence.OnEntry(Level + 1, true))
				{
					ChangeAnimation(CatPose::CurlUp);
				}
				if (CurledUp <= Sequence.Ages()[1])
				{
					Sequence.SetStep(Level + 1, 1);
				}
				return false;
			}
			if (Sequence.OnEntry(Level + 1, true))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
				SetAnimation(CatPose::CurlUp);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, Sits);
			}
			return false;
		default:
			return true;
		}
	}

	void FAtticCat::Nuzzle()
	{
		if (Sequence.Steps()[1] == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(CatPose::Nuzzle);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			else if ((Body.Motion.ContactFlags & Contact::SecondWindow) == 0 && (Mistress == nullptr
				|| Mistress->Action() != ObjectAction::Idle))
			{
				Sequence.SetStep(1, 1);
			}
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			SkipToMarker();
		}
		if (AnimationEnded())
		{
			EndAction(0);
		}
	}

	void FAtticCat::KeepStill()
	{
		if (Sequence.Steps()[1] == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				SkipToMarker();
			}
			const int32 Playing = BodySprite.Animation;
			if (Playing == MapAnimation(10004) || Playing == MapAnimation(10000)
				|| (Body.Motion.ContactFlags & Contact::CancelWindow) != 0 || AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			SetVelocity({0.0f, 0.0f});
			ChangeAnimation(10000);
		}
		if (Mistress == nullptr || !(Mistress->HandlesCat() || Mistress->CarriesCat()))
		{
			EndAction(0);
		}
	}
}
