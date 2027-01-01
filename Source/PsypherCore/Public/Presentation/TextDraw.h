#pragma once

#include "Foundation/Types.h"
#include "Presentation/DrawTypes.h"
#include "Presentation/GpuState.h"
#include "Simulation/Math/Matrix44.h"
#include "Text/TextLayout.h"

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace Psypher::Presentation
{
	namespace TextGlyphFlags
	{
		constexpr uint8 Hidden = 0x02;
	}

	/** A glyph's quad as the text's display item holds it. */
	struct FTextGlyph
	{
		/** The corners in the order they are drawn, a fan of four. */
		std::array<std::array<float, 2>, 4> Corners{};
		/** Each corner's place in the page, in texels. */
		std::array<std::array<float, 2>, 4> Texels{};
		std::array<uint8, 4> Colour{};
		/** The page of the font's picture the letter is on. */
		uint8 Page = 0;
		uint8 Flags = 0;
	};

	/**
	 * A glyph as its text's reveal shows it at a clock: hidden before its start, its alpha grown over its fade, moved in
	 * its reveal's steps three to eight when it pops; its corners moved by an offset.
	 */
	PSYPHERCORE_API FTextGlyph RevealedGlyph(const FGlyphQuad& Quad, float Clock, std::array<float, 2> Offset);

	/** A text's display item: its glyphs, the font's picture, its matrix, colour and blend. */
	struct FTextDrawItem
	{
		Simulation::FMatrix44 World = Simulation::FMatrix44::Identity();
		/** 0 over, 1 adding, 2 subtracting; any other value blends every factor to zero. */
		int32 Blend = 0;
		std::array<uint8, 4> Colour = {0xFF, 0xFF, 0xFF, 0xFF};
		std::span<const FTextGlyph> Glyphs;
		/** The set of the font's pages; without one nothing is drawn. */
		std::optional<uint32> Picture;
		std::optional<FScreenMask> Mask;
	};

	struct FTextVertex
	{
		std::array<float, 2> Position{};
		std::array<float, 4> Colour{};
		std::array<float, 2> Texel{};
	};

	/** A glyph drawn: a fan of four vertices from its page. */
	struct FTextQuad
	{
		FTextureReference Texture;
		std::array<FTextVertex, 4> Vertices{};
	};

	/** What the text's draw asks of the GPU: its shaders, blend, transform, the mask, and each glyph that shows. */
	struct FTextDraw
	{
		bool Visible = false;
		uint32 VertexShader = 0;
		uint32 PixelShader = 0;
		FBlendState Blend;
		std::array<float, 16> Transform{};
		std::optional<FScreenMask> Mask;
		std::vector<FTextQuad> Quads;
	};

	/** The pages' sampler: bilinear, the coordinates in texels. */
	inline constexpr FSampler TextPageSampler = {ETextureAddress::Wrap, ETextureAddress::Wrap, true, true};
	/** The mask's sampler: nearest, the coordinates from 0 to 1. */
	inline constexpr FSampler TextMaskSampler = {};
	/** The text's depth state as the original sets it: the test off, its write on. */
	inline constexpr FDepthState TextDepth = {false, true, EDepthCompare::Always};

	/**
	 * A text drawn as the framework's display item draws it: its glyphs that are not hidden and whose alpha, the item's
	 * times their own, is not zero, each a fan of its corners, in its colour times the item's.
	 */
	PSYPHERCORE_API FTextDraw DrawText(const FTextDrawItem& Item, const FDrawView& View);
}
