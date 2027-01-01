#pragma once

#include "Presentation/DrawTypes.h"
#include "Simulation/RefinedView.h"

#include <array>
#include <optional>

namespace Psypher::Simulation
{
	struct FSprite;
}

namespace Psypher::Presentation
{
	class FDisplayList;

	struct FShadowFloorEnd
	{
		float X = 0, Y = 0;
		float ShadowLength = 0, ShadowScale = 0;
	};

	struct FShadowFloor
	{
		FShadowFloorEnd Start, End;
		float AngleDegrees = 0;
		const FShadowFloor* Previous = nullptr;
		const FShadowFloor* Next = nullptr;
	};

	struct FCircularShadow
	{
		/** The sprite's position across the stage, including its lap on looping stages. */
		float StageX = 0;
		float SpriteY = 0, GroundY = 0;
		float RadiusX = 0, RadiusY = 0;
		std::optional<std::array<float, 2>> HorizontalBounds;
		uint8 Alpha = 255;
		/** The object's current horizontal lap offset for its floor segments. */
		float FloorOffsetX = 0;
		const FShadowFloor* Floor = nullptr;
	};

	struct FShadowDamageBounds
	{
		/** The actor's eligible damage rectangle edges and the stage's width multiplier and padding. */
		float Left, Right, Scale, Padding;
	};

	/** Horizontal bounds carried by one actor across consecutive circular-shadow draws. */
	class PSYPHERCORE_API FCircularShadowBounds
	{
	public:
		std::optional<std::array<float, 2>> Update(const Simulation::FSprite& Sprite, float HorizontalScale,
			float Radius, std::optional<FShadowDamageBounds> Damage);

	private:
		static constexpr float Unset = 100000.0f;
		std::array<float, 2> Edges{Unset, Unset};
	};

	struct FCircularShadowStyle
	{
		/** Width and depth at full height, as a fraction of the input radii, and the two independent height ranges. */
		float MinimumScale, ScaleHeight, FadeHeight;
		float FloorHeight, ReversedFloorHeight;
		float RenderScale;
	};

	struct FCircularShadowView
	{
		Simulation::FMatrix44 StageView = Simulation::FMatrix44::Identity();
		FRefinedView Placement;
		/** Without a camera the floor endpoints stay in stage coordinates and the visibility check is skipped. */
		std::optional<float> CameraZoom;
		/** Where the picture's edges stand across, when it is wider than the camera's view. */
		std::optional<std::array<float, 2>> Edges;
		uint32 Picture = 0;
		FTextureSize TextureSize;
		std::optional<FScreenMask> Mask;
	};

	/** Queue the textured shadow in view 0, layer 3, against the current floor and its immediate neighbours. */
	PSYPHERCORE_API void QueueCircularShadow(FDisplayList& List, const FCircularShadow& Shadow,
		const FCircularShadowStyle& Style, const FCircularShadowView& View);
}
