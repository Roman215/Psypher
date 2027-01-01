#include "Simulation/Objects/RefinedObjects.h"

#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Props/StagePiece.h"

#include <iterator>

namespace Psypher
{
	FStagePiece* FRefinedObjects::PieceOf(int32 ItemIndex) const
	{
		for (FRefinedObject* Body : List)
		{
			if (Body->ObjectType == FStagePiece::Type && static_cast<const FStagePiece*>(Body)->ItemIndex == ItemIndex)
			{
				return static_cast<FStagePiece*>(Body);
			}
		}
		return nullptr;
	}

	void FRefinedObjects::SetDownPieces()
	{
		if (Fixtures == nullptr)
		{
			return;
		}
		// The factory's own at no level of a round's; each on the side its file says (the enemies', the player's, anyone's).
		const auto Make = [this](std::unique_ptr<FRefinedObject> Fresh, int32 Side)
		{
			FRefinedObject& Kept = Adopt(std::move(Fresh));
			Kept.Group = Side;
			Kept.bAlternateGrowth = !Settings.bRoundFlag0;
			Kept.Prepare(0, Settings.Difficulty);
		};
		constexpr int32 Sides[] = {0, 1, 3};
		for (const FStageFixtures::FPiece& Piece : Fixtures->Pieces)
		{
			const FStageItemState* State = Fixtures->State(Piece.ItemIndex);
			if (State == nullptr || State->GroupHidden)
			{
				continue;
			}
			Make(std::make_unique<FStagePiece>(*Piece.Sprites, Registry, Generator, Piece.Fields, Piece.ItemIndex,
				static_cast<uint32>(Piece.View), State->Destroyed),
				Piece.Fields.DamagedType < std::size(Sides) ? Sides[Piece.Fields.DamagedType] : 0);
		}
		if (Items != nullptr && !Flown() && (Fixtures->HasPoisonedFloors() || Fixtures->HasPoisonedAir()))
		{
			Make(std::make_unique<FStageHazard>(*Items, Registry, Generator, Fixtures->HasPoisonedAir()), 0);
		}
	}
}
