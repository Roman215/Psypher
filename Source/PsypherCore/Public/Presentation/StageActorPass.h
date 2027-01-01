#pragma once

#include "Presentation/StageScenery.h"
#include "Simulation/ActorGround.h"
#include "Simulation/ActorPlacement.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/MovingPlatformRide.h"
#include "Simulation/PlayerInventory.h"
#include "Simulation/TaskSequence.h"
#include "Simulation/Sprites/ActorStageCollision.h"

#include <functional>

namespace Psypher::Presentation
{
	using FActorLapChange = std::function<void(std::size_t Slot, float Displacement)>;

	/** Stage-owned actor state used during the two object-manager collision passes. */
	struct FStageActorBody
	{
		FActorStageMotion Motion;
		FActorGroundState Ground;
		FActorEntrance Entrance;
		FActorEntranceTraits EntranceTraits;
		FActorDrops Drops;
		FMovingPlatformRide Platform;
		FActorMirrorContact Mirror;
		FActorStageMotionRules MotionRules;
		FActorGroundRules GroundRules;
		Simulation::FActorStageCollider Collider;
		Simulation::FSprite* Sprite = nullptr;
		int32 MovementClass = 0;
		bool Participates = false, SuppliesCollision = false;
		bool IgnoresObjectPause = false, PreserveVerticalSpeed = false;
		bool IgnoreMirror = false;
		bool IgnorePlatformMotion = false;

		/** Called in the actor's own position update, before the manager resolves the new position. */
		PSYPHERCORE_API void ApplyPlatformMotion(const FStageFloorCollision& Floors, float Drag, Simulation::EMultiplyAdd Arithmetic);
		/** Refresh this body's lap, walls, support and mirror without clearing the stage's occupancy. */
		PSYPHERCORE_API void ResolveStageContact(FStageCameraLayout& Layout, std::size_t Slot = 0,
			const FActorLapChange& OnLapChange = {});
	};

	struct FStageObjectHold
	{
		bool Manager = false, Objects = false;
	};

	/** Both passes visit actors in registration order. Scenery follows actor geometry. */
	PSYPHERCORE_API void BuildStageActorCollision(FStageCameraLayout& Layout, std::span<const FStageActorBody> Actors,
		std::span<FStageScenerySprite> Scenery, const FStageLayers* Layers, FStageObjectHold Hold);

	PSYPHERCORE_API void ResolveStageActorGround(FStageCameraLayout& Layout, std::span<FStageActorBody> Actors,
		FStageObjectHold Hold, const FActorLapChange& OnLapChange = {});
}
