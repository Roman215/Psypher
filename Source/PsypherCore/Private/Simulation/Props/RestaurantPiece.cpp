#include "Simulation/Props/RestaurantPiece.h"

#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		constexpr int32 Standing = 10000, Unfolding = 20000;
		/** Each piece standing, and unfolding in the look before; the seat's by her character, two each. */
		constexpr int32 Looks[FRestaurantPiece::Variants] = {0x27, 0x25, 0x31};
		constexpr int32 SeatStride = 2;
		/** The seat stands behind the table and the kitchen. */
		constexpr int32 SeatRank = 1, PieceRank = 8;
	}

	FRestaurantPiece::FRestaurantPiece(const FSpriteAnimationSet& PieceAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 PieceVariant)
		: FRefinedObject(PieceAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = PieceVariant;
		DrawRank = Variant == Seat ? SeatRank : PieceRank;
	}

	int32 FRestaurantPiece::MapAnimation(int32 Request)
	{
		if (Request != Standing && Request != Unfolding)
		{
			return -1;
		}
		int32 Look = Looks[Variant];
		if (Variant == Seat && Objects != nullptr)
		{
			if (FRefinedObject* Player = Objects->Player())
			{
				Look += Player->AsPlayer()->Character * SeatStride;
			}
		}
		return Request == Standing ? Look : Look - 1;
	}

	void FRestaurantPiece::EndAction(int32)
	{
		Request(ObjectAction::Idle);
	}

	void FRestaurantPiece::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				ObjectFlags[0] |= Object::NoPush | Object::TwentyFour | Object::Twenty;
				Step();
			}
			return true;
		});
	}

	void FRestaurantPiece::Step()
	{
		switch (Action())
		{
		case ObjectAction::Entrance:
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
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(Unfolding);
			}
			if (AnimationEnded() || BodySprite.MainTrackTurnedBack())
			{
				EndAction(0);
			}
			return;
		case ObjectAction::Idle:
			IdleAction();
			return;
		default:
			return;
		}
	}
}
