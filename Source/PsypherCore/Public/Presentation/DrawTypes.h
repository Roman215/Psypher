#pragma once

#include "Foundation/Types.h"
#include "Simulation/Math/Matrix44.h"

namespace Psypher::Presentation
{
	/** A texture as a draw names it: a set of textures (a sprite's picture, a font's pages, a mask's) and an index in it. */
	struct FTextureReference
	{
		uint32 Set = 0;
		int32 Index = 0;

		friend bool operator==(const FTextureReference&, const FTextureReference&) = default;
	};

	/** The picture a snapshot keeps of what has been drawn: no file's. */
	inline constexpr FTextureReference KeptPicture{0xFFFFFFFF, 0};
	/** What has been drawn into the stage's target, the screen's size: no file's either. */
	inline constexpr FTextureReference StagePicture{0xFFFFFFFE, 0};
	/** The screen as it stands, for what is drawn into its copy (`FScreenPassItem`). */
	inline constexpr FTextureReference ScreenPicture{0xFFFFFFFD, 0};

	struct FTextureSize
	{
		uint32 Width = 0;
		uint32 Height = 0;
	};

	/**
	 * A texture what is drawn is multiplied by, laid over the screen in a rectangle of its own (in the clip space's
	 * units): the framework's mask, in force for every item queued while it is set.
	 */
	struct FScreenMask
	{
		FTextureReference Texture;
		float X = 0.0f;
		float Y = 0.0f;
		float Width = 0.0f;
		float Height = 0.0f;
	};

	/** The view an item is drawn in: its matrix to the screen's clip space, its matrix to pixels, the screen's size. */
	struct FDrawView
	{
		Simulation::FMatrix44 Clip = Simulation::FMatrix44::Identity();
		Simulation::FMatrix44 Pixels = Simulation::FMatrix44::Identity();
		float Width = 0.0f;
		float Height = 0.0f;
	};

	/** World times the view's clip matrix, transposed: the transform a vertex shader takes. */
	PSYPHERCORE_API std::array<float, 16> ClipTransform(const Simulation::FMatrix44& World, const FDrawView& View);
}
