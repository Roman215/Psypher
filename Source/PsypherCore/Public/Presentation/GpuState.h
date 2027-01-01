#pragma once

#include "Foundation/Types.h"

namespace Psypher::Presentation
{
	/** A blend factor: what the incoming colour (the source) or the colour drawn over (the destination) is scaled by. */
	enum class EBlendFactor : uint8
	{
		Zero,
		One,
		SourceColour,
		OneMinusSourceColour,
		SourceAlpha,
		OneMinusSourceAlpha,
		DestinationAlpha,
		OneMinusDestinationAlpha,
		DestinationColour,
		OneMinusDestinationColour,
	};

	/** How the scaled source and destination combine. */
	enum class EBlendFunction : uint8
	{
		Add,
		/** Source less destination. */
		Subtract,
		Minimum,
		Maximum,
		/** Destination less source. */
		ReverseSubtract,
	};

	struct FBlendEquation
	{
		EBlendFactor Source = EBlendFactor::Zero;
		EBlendFunction Function = EBlendFunction::Add;
		EBlendFactor Destination = EBlendFactor::Zero;

		friend bool operator==(const FBlendEquation&, const FBlendEquation&) = default;
	};

	/**
	 * How a draw's colour meets what is drawn: off (the colour replaces it), or one equation for colour and alpha, or
	 * the colour's equation and the alpha's apart.
	 */
	struct FBlendState
	{
		bool Enabled = false;
		bool SeparateAlpha = false;
		FBlendEquation Colour;
		FBlendEquation Alpha;

		friend bool operator==(const FBlendState&, const FBlendState&) = default;
	};

	/**
	 * The blend of the framework's blend modes, which the sprites' parts and the group buffer take: 0 and 6 over, 1
	 * adding, 2 subtracting (each by the source's alpha), 3, 4 and 5 the same by the destination's alpha. Any other
	 * mode leaves blending on with every factor zero.
	 */
	PSYPHERCORE_API FBlendState BlendForMode(int32 Mode);
	/** The blends of a text's letters and of a shape: 0 over, 1 adding, 2 subtracting; any other mode has every factor zero. */
	PSYPHERCORE_API FBlendState BlendForText(int32 Mode);
	PSYPHERCORE_API FBlendState BlendForShape(int32 Mode);

	enum class EDepthCompare : uint8
	{
		Never,
		Less,
		Equal,
		LessEqual,
		Greater,
		NotEqual,
		GreaterEqual,
		Always,
	};

	/** The depth test: whether a draw is tested against the depth drawn, by what comparison, and writes its own. */
	struct FDepthState
	{
		bool Test = false;
		bool Write = false;
		EDepthCompare Compare = EDepthCompare::Never;

		friend bool operator==(const FDepthState&, const FDepthState&) = default;
	};

	/** What a texture coordinate outside the texture reads. */
	enum class ETextureAddress : uint8
	{
		Wrap,
		Mirror,
		Clamp,
	};

	/** How a texture is read: its coordinates' range and addressing, and its filter. */
	struct FSampler
	{
		ETextureAddress U = ETextureAddress::Wrap;
		ETextureAddress V = ETextureAddress::Wrap;
		bool Bilinear = false;
		/** The coordinates count texels rather than run from 0 to 1 across the texture. */
		bool Texels = false;

		friend bool operator==(const FSampler&, const FSampler&) = default;
	};

	/** How a draw's vertices make shapes. */
	enum class EPrimitive : uint8
	{
		Points,
		Lines,
		LineStrip,
		Triangles,
		TriangleStrip,
		TriangleFan,
		/** Each four vertices a quadrilateral. */
		Quads,
	};
}
