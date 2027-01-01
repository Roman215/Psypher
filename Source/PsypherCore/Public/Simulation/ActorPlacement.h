#pragma once

#include "Simulation/StageCamera.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Random/MersenneTwister.h"

namespace Psypher
{
	/** Results supplied by the actor class's entrance animation and height queries. */
	struct FActorEntranceTraits
	{
		bool HasWalkAnimation = false, HasEntryAnimation = false;
		bool SuppliesEntryHeight = false, FloatsAboveFloor = false;
		float EntryHeight = 0;
	};

	struct FActorEntrance
	{
		FStagePoint Target{};
		float Facing = 1, OffsetZ = 0;
		int32 Mode = 0;
		bool UsedPortalFallback = false;
		/** Set during actor creation for a non-player while round flag zero is clear. */
		bool FactoryFlag6 = false;
	};

	struct FStagePlacementContext
	{
		const FStageCameraLayout& Stage;
		Simulation::FMersenneTwister& Random;
		float LaneLeft = 0, LaneRight = 0, CameraY = 0;
		int32 StageType = 0;
		std::span<const FMapPortalFields> Portals{};
		Simulation::EMultiplyAdd Arithmetic = Simulation::EMultiplyAdd::Rounded;
	};

	/** Resolve the destination and return the initial body XY. AbsolutePosition is the arrangement's
	 * current absolute point, which can differ from the authored XY. */
	PSYPHERCORE_API FStagePoint PlaceStageActor(FActorEntrance& Entrance, const FActorEntranceTraits& Traits,
		int32 Type, int32 Variant, const FCharacterFields& Definition, uint32 Ordinal, FStagePoint AbsolutePosition,
		float PlayerX, const FStagePlacementContext& World);
}
