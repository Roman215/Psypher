#pragma once

#include "Formats/ItemTree.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Simulation/StageTints.h"

namespace Psypher { class FStageFloorCollision; class FStageLayers; struct FStageLayerEvent; }

namespace Psypher::Presentation
{
	struct FStageSceneryItem
	{
		FSpriteFields Fields;
		int32 ItemIndex;
		int16 View;
	};

	/** Scenery in stage-entry order. The item index counts all descendants before activation filtering. */
	PSYPHERCORE_API std::vector<FStageSceneryItem> StageSceneryItems(const FItemTree& Stage);

	struct FStageScenerySprite
	{
		FStageSceneryItem Item{};
		Simulation::FSprite Sprite;
		FRefinedSpriteEvents Events;
		Simulation::FMatrix44 DrawMatrix = Simulation::FMatrix44::Identity();
		std::array<float, 4> Bounds{100000, 100000, -100000, -100000};
		/** Its own fog, and the one its layer's colouring areas lay over that; neither shows with the switch off. */
		FItemColour Fog{}, AreaFog{255, 255, 255, 0};
		bool bFogs = false;
		bool HasEvents = false;
		uint16 WaitTicks = 0;

		/** Bind a loaded animation set on stage entry or when the item is reactivated. */
		PSYPHERCORE_API bool Bind(const FStageSceneryItem& Definition, const FSpriteAnimationSet& Animations, bool StartAtEnd = false);
		PSYPHERCORE_API bool Bind(const FStageSceneryItem& Definition, const FSpriteAnimationSet& Animations, FStageLayers& Layers);
		/** Handle immediate rebinding on a branch change. Refresh requests are serviced on the item's update pass. */
		PSYPHERCORE_API bool OnLayerEvent(const FStageLayerEvent& Event);
		PSYPHERCORE_API bool UpdateLayerItem(FStageLayers& Layers);
		/** The sprite's resource must be bound. An ordinary refresh preserves the current animation's clock. */
		PSYPHERCORE_API bool Prepare(const FStageSceneryItem& Definition, bool StartAtEnd = false);
		/** What its layer's colouring areas give it. */
		PSYPHERCORE_API void TakeTint(const FStageTint& Tint, const FTintUse& Use);
		PSYPHERCORE_API void AdvanceWait(bool Suspended, const FStageLayers* Layers = nullptr);
		PSYPHERCORE_API void SynchronizeToCamera(float CameraX, bool ExternallyDriven, bool PoseThisPass,
			const FStageLayers* Layers = nullptr);
		PSYPHERCORE_API void SubmitFloors(FStageFloorCollision& Stage, const FStageLayers* Layers = nullptr);
	};
}
