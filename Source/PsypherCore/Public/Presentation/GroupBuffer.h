#pragma once

#include "Foundation/Types.h"
#include "Presentation/DrawTypes.h"
#include "Presentation/GpuState.h"

#include <array>

namespace Psypher::Presentation
{
	/**
	 * The group buffer: a surface of the screen's size a translucent sprite's parts are drawn into before the whole is
	 * laid over the scene with the sprite's alpha, so its parts do not show through each other. Its box is the sprite's
	 * clipped extent in pixels.
	 */

	/** A corner of a quad the group buffer draws: its place and the place it reads in a surface (0 to 1 across). */
	struct FGroupVertex
	{
		std::array<float, 2> Position{};
		std::array<float, 2> Texel{};
	};

	/**
	 * The buffer begun for the adding and subtracting blends: the box cleared to transparent black in it, a quad whose
	 * corners are pixels of a window of a fixed size, replacing what the buffer held.
	 */
	struct FGroupClear
	{
		std::array<std::array<float, 2>, 4> Corners{};
		std::array<float, 2> Window{};
	};

	/**
	 * The buffer begun for the plain blends: the scene's box copied into it, blended over what the buffer held by the
	 * scene's alpha; the corners in the clip space.
	 */
	struct FGroupCopy
	{
		std::array<FGroupVertex, 4> Vertices{};
	};

	/**
	 * The buffer's box laid over the scene, white at the sprite's alpha, by the sprite's blend; the corners in the clip
	 * space.
	 */
	struct FGroupLay
	{
		std::array<FGroupVertex, 4> Vertices{};
		float Alpha = 0.0f;
		FBlendState Blend;
	};

	/** The clear's blend: the colour replaces what was there. */
	inline constexpr FBlendState GroupClearBlend = {
		false, false, {EBlendFactor::One, EBlendFunction::Add, EBlendFactor::Zero}, {}};
	/** The copy's blend: over, by the source's alpha. */
	inline constexpr FBlendState GroupCopyBlend = {true, true,
		{EBlendFactor::SourceAlpha, EBlendFunction::Add, EBlendFactor::OneMinusSourceAlpha},
		{EBlendFactor::SourceAlpha, EBlendFunction::Add, EBlendFactor::OneMinusSourceAlpha}};

	/** The box's pixels, the screen's size (the framework's), and the size of the surface the quad reads. */
	PSYPHERCORE_API FGroupClear BeginGroupAdding(const std::array<int16, 4>& Box);
	PSYPHERCORE_API FGroupCopy BeginGroupOver(const std::array<int16, 4>& Box, float ScreenWidth, float ScreenHeight,
		FTextureSize Scene);
	PSYPHERCORE_API FGroupLay EndGroup(const std::array<int16, 4>& Box, uint8 Alpha, int32 Blend, float ScreenWidth,
		float ScreenHeight, FTextureSize Buffer);
}
