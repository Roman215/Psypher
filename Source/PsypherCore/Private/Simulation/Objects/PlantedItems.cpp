#include "Simulation/Objects/RefinedObjects.h"

#include "Simulation/Items/WorldItem.h"
#include "Simulation/Props/HangingFruit.h"
#include "Simulation/Props/Livestock.h"

#include <algorithm>

namespace Psypher
{
	void FRefinedObjects::AddPlanted(FWorldItem& Item)
	{
		if (std::ranges::find(Planted, &Item) == Planted.end())
		{
			Planted.push_back(&Item);
		}
	}

	void FRefinedObjects::RemovePlanted(const FWorldItem& Item)
	{
		std::erase(Planted, &Item);
	}

	FHangingFruit* FRefinedObjects::HangFruit(FRefinedObject& Plant, std::array<float, 2> Offset)
	{
		if (Items == nullptr)
		{
			return nullptr;
		}
		auto Fresh = std::make_unique<FHangingFruit>(*Items, Registry, Generator, Plant, Offset);
		FHangingFruit& Kept = *Fresh;
		Adopt(std::move(Fresh));
		// The factory's own, at its plant's level: on the enemies' side, its growth the alternate outside the round's
		// first flag.
		Kept.Group = 0;
		Kept.bAlternateGrowth = !Settings.bRoundFlag0;
		Kept.EnterLevel(Plant.Level(), Settings.Difficulty);
		Kept.Body.Motion.Position = Plant.Body.Motion.Position;
		Kept.Body.Motion.Previous = Plant.Body.Motion.Position;
		return &Kept;
	}

	FLivestock* FRefinedObjects::MakeLivestock(int32 Type, const FRefinedObject* Maker, std::array<float, 2> Place,
		float Facing, bool bYoung)
	{
		if (Items == nullptr)
		{
			return nullptr;
		}
		std::unique_ptr<FLivestock> Fresh;
		if (Type == FSheep::Type)
		{
			Fresh = std::make_unique<FSheep>(*Items, Registry, Generator, Maker);
		}
		else if (Type == FChicken::Type)
		{
			Fresh = std::make_unique<FChicken>(*Items, Registry, Generator, Maker, bYoung);
		}
		if (!Fresh)
		{
			return nullptr;
		}
		FLivestock& Kept = *Fresh;
		Adopt(std::move(Fresh));
		Kept.Enter(Place, Facing);
		return &Kept;
	}
}
