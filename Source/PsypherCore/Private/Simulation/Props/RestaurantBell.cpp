#include "Simulation/Props/RestaurantBell.h"

#include "Simulation/Npcs/RestaurantCook.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <iterator>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** Its hanging look in each round from the first; another's is the first's. It swings in the looks that follow. */
		constexpr int32 Looks[] = {0x3B, 0x41, 0x35, 0x38, 0x47, 0x44, 0x32, 0x3E};
		constexpr int32 Hanging = 10000, Ringing = 10001;
		/** The cook comes this far to its right, on the floor under a point this far above its place. */
		constexpr float CookAcross = 300.0f, FloorProbe = 100.0f;
	}

	FRestaurantBell::FRestaurantBell(const FSpriteAnimationSet& BellAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedObject(BellAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
	}

	int32 FRestaurantBell::MapAnimation(int32 Request)
	{
		if (Request != Hanging && Request != Ringing)
		{
			return -1;
		}
		const int32 Round = Settings().Round;
		const int32 Look = 1 <= Round && Round <= static_cast<int32>(std::size(Looks)) ? Looks[Round - 1] : Looks[0];
		if (Request == Hanging)
		{
			return Look;
		}
		return Look + (bStruckFromRight ? 1 : 2);
	}

	void FRestaurantBell::EndAction(int32)
	{
		Request(ObjectAction::Idle);
	}

	void FRestaurantBell::AfterHit(FHitRecord& Hit)
	{
		bStruckFromRight = Hit.KnockbackDirection < 0.0f;
	}

	void FRestaurantBell::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				BeforeStep();
				Step();
			}
			return true;
		});
	}

	void FRestaurantBell::BeforeStep()
	{
		constexpr uint32 One = 1u << 0, Eight = 1u << 8, Ten = 1u << 10, NoNumbers = 1u << 11;
		FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (Player != nullptr && Player->AsPlayer()->InSceneAction())
		{
			ObjectFlags[0] |= Object::Sixteen;
		}
		ObjectFlags[0] |= Object::TwentyFour | Object::NoPush | Object::Twenty;
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless | One | Ten | NoNumbers | Eight | Object1::Unstoppable
			| Object1::AlwaysFlinches;
		DrawLayer = 1;
	}

	void FRestaurantBell::Step()
	{
		switch (Action())
		{
		case ObjectAction::Entrance:
			// Its files are the stage's own: it appears at once and is readied.
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, 1);
				return;
			}
			Appear();
			Request(ObjectAction::Readied);
			return;
		case ObjectAction::Readied:
			ObjectFlags[0] |= Object::Sixteen;
			ObjectFlags[1] |= Object1::Weightless;
			EndAction(0);
			return;
		case ObjectAction::Idle:
			IdleAction();
			return;
		case ObjectAction::Flinch:
			RingAction();
			return;
		default:
			return;
		}
	}

	void FRestaurantBell::RingAction()
	{
		constexpr uint32 TwentySeven = 1u << 27;
		constexpr float RingingGravity = 0.1f;
		if (Sequence.OnEntry(0, true))
		{
			SetAnimation(Ringing);
		}
		Gravity = RingingGravity;
		ObjectFlags[0] |= Object::OwnMotion | TwentySeven;
		if (!AnimationEnded() && !BodySprite.MainTrackTurnedBack())
		{
			return;
		}
		SetVelocity({});
		if (!bAnswered)
		{
			bAnswered = true;
			const std::array<float, 2> Place = Body.Motion.Position;
			const float X = Place[0] + CookAcross;
			FRestaurantCook::Bring(*this, Animations, {X, FloorHeightAt({X, Place[1] - FloorProbe})}, 1.0f);
			if (Objects != nullptr)
			{
				Objects->Lessons.CookCame();
			}
		}
		EndAction(0);
	}
}
