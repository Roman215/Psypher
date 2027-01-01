#pragma once

#include "Formats/ItemTree.h"
#include "Presentation/DrawTypes.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace Psypher
{
	struct FStageCameraLayout;
	struct FStageCameraBounds;
	struct FLinkedStageFloor;
}

namespace Psypher::Presentation
{
	class FDisplayList;
	struct FCircularShadow;
	struct FCircularShadowStyle;
	struct FCircularShadowView;

	struct FStageShadowEnd
	{
		std::array<float, 2> Position{};
		FItemShadow Shape;
		float LinkX = 0;
		bool Open = false;
		/** Index in the linked floor list, before visibility selection. */
		std::optional<std::size_t> Neighbour;
	};

	struct FStageShadowFloor
	{
		uint8 Type = 0;
		uint8 Group = 0;
		bool Fade = false;
		FStageShadowEnd Left, Right;
	};

	struct FStageShadowView
	{
		float Left = 0, Right = 0, Top = 0, Bottom = 0;
		bool Loop = false;
		float StageWidth = 0, FloorPeriod = 0, FloorReach = 0;
	};

	/** The shadow collector uses the character lane's cached corners and the stage's prepared lap sizes. */
	PSYPHERCORE_API FStageShadowView StageShadowViewOf(const FStageCameraLayout& Layout,
		const FStageCameraBounds& CharacterLaneBounds);

	/** A floor after its stage has resolved its endpoints, shadow fields and neighbours. */
	PSYPHERCORE_API FStageShadowFloor PrepareStageShadowFloor(const FFloorFields& Floor,
		std::optional<std::size_t> Previous, std::optional<std::size_t> Next, float StageLeft, float StageRight, bool Loop);

	struct FShadowStageLimits
	{
		float Left, Right;
		bool Loop;
		/** The character lane's LoopX for seam searches and the stage's floor period for snapping endpoints. */
		float StageWidth, FloorPeriod;
	};

	/** Active floor items under stage lanes, in tree order. Builds the linked walkable and ride-through groups. */
	PSYPHERCORE_API std::vector<FStageShadowFloor> BuildStageShadowFloors(std::span<const FFloorFields> Floors,
		const FShadowStageLimits& Limits);

	/** Use the collision owner's linked floors so contact indices select the same shadow geometry. */
	PSYPHERCORE_API std::vector<FStageShadowFloor> StageShadowFloorsOf(std::span<const FLinkedStageFloor> Linked,
		float Left, float Right, bool Loop);

	/** Submit an actor shadow against its contact floor in the linked stage list. */
	PSYPHERCORE_API void QueueCircularStageShadow(FDisplayList& List, const FCircularShadow& Shadow,
		const FCircularShadowStyle& Style, const FCircularShadowView& View,
		std::span<const FStageShadowFloor> Floors, std::size_t Contact);

	/** The real floors in collision-list order. A looping floor can contribute a second copy. */
	PSYPHERCORE_API std::vector<FStageShadowFloor> VisibleStageShadowFloors(
		std::span<const FStageShadowFloor> Floors, const FStageShadowView& View);

	struct FStageShadowMaterial
	{
		uint32 View;
		FTextureReference Surface;
		float RenderScale;
		float EdgeLength;
		float Cut;
		float VerticalOffset;
		std::optional<FScreenMask> Mask;
	};

	/** Switch to the shadow surface and queue its black rectangle before the objects. */
	PSYPHERCORE_API void BeginStageShadowTarget(FDisplayList& List, std::optional<FScreenMask> Mask = {});
	/** Return to the frame target after the objects, before compositing onto the stage. */
	PSYPHERCORE_API void EndStageShadowTarget(FDisplayList& List);

	/** Queue type 1's unfaded vertical bands from the stage target, including open and cut ends. */
	PSYPHERCORE_API void QueueVerticalStageShadow(FDisplayList& List, const FStageShadowFloor& Floor,
		const FStageShadowMaterial& Material);

	struct FStageShadowProfileStyle
	{
		float FloorHeight, ReversedFloorHeight;
		float ReversedWallHeight, ReversedCompression, ReversedYOffset;
		float FadeEdgeRate;
	};

	/** Composite the floor's shadow surface into the stage view. */
	PSYPHERCORE_API void QueueStageShadow(FDisplayList& List, const FStageShadowFloor& Floor,
		const FStageShadowMaterial& Material, const FStageShadowProfileStyle& Style);
}
