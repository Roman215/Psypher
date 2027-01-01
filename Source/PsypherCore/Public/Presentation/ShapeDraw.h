#pragma once

#include "Foundation/Types.h"
#include "Presentation/DrawTypes.h"
#include "Presentation/GpuState.h"
#include "Simulation/Math/Matrix44.h"

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace Psypher::Presentation
{
	/** A shape's vertex as its display item holds it (and the GPU reads it): its place, colour and texture coordinate. */
	struct FShapeVertex
	{
		std::array<float, 3> Position{};
		std::array<uint8, 4> Colour{};
		std::array<float, 2> Texel{};

		friend bool operator==(const FShapeVertex&, const FShapeVertex&) = default;
	};

	/** How a shape's vertices are read: the GPU's primitives, and rectangles each given by two opposite corners. */
	enum class EShapeKind : uint32
	{
		Points,
		Lines,
		LineStrip,
		Triangles,
		TriangleStrip,
		TriangleFan,
		Rectangles,
		Quads,
	};

	namespace ShapeDrawFlags
	{
		constexpr uint32 Bilinear = 0x01;
		constexpr uint32 CullBack = 0x02;
		/** The depth test passes only what is nearer than what is drawn (else always). */
		constexpr uint32 DepthLess = 0x04;
		/** The texture coordinates run from 0 to 1 across the texture (else they count texels). */
		constexpr uint32 Normalized = 0x08;
		/** The texture's alpha is not read. */
		constexpr uint32 OpaqueTexture = 0x20;
	}

	/** A shape's display item: its vertices, how they are read, a texture or none, blend and flags. */
	struct FShapeDrawItem
	{
		Simulation::FMatrix44 World = Simulation::FMatrix44::Identity();
		/** An `EShapeKind`; any other value draws nothing (the states are set all the same). */
		uint32 Kind = 0;
		/** 0 over, 1 adding, 2 subtracting; any other value blends every factor to zero. */
		int32 Blend = 0;
		/** The addressing across and down: 0 clamped, 1 wrapped, 2 mirrored; any other value wrapped. */
		int32 AddressU = 0;
		int32 AddressV = 0;
		uint32 Flags = 0;
		std::span<const FShapeVertex> Vertices;
		std::optional<FTextureReference> Texture;
		std::optional<FScreenMask> Mask;
	};

	/** What the shape's draw asks of the GPU. */
	struct FShapeDraw
	{
		FDepthState Depth;
		bool CullBack = false;
		FBlendState Blend;
		uint32 VertexShader = 0;
		uint32 PixelShader = 0;
		std::array<float, 16> Transform{};
		/** With a texture, the coordinates' scale the vertex shader takes (always one). */
		std::optional<std::array<float, 2>> TextureScale;
		std::optional<FTextureReference> Texture;
		FSampler Sampler;
		/** The mask, bound after the texture (or first, without one). */
		std::optional<FScreenMask> Mask;
		/** The primitive drawn and its vertices (the rectangles made quads); none for a kind that draws nothing. */
		std::optional<EPrimitive> Primitive;
		std::vector<FShapeVertex> Vertices;
	};

	/** The mask's sampler for shapes: nearest, clamped, the coordinates from 0 to 1. */
	inline constexpr FSampler ShapeMaskSampler = {ETextureAddress::Clamp, ETextureAddress::Clamp, false, false};

	/** A shape drawn as the framework's display item draws it. */
	PSYPHERCORE_API FShapeDraw DrawShape(const FShapeDrawItem& Item, const FDrawView& View);
}
