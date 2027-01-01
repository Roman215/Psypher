#include "Presentation/ShapeDraw.h"

namespace Psypher::Presentation
{
	namespace
	{
		/** The vertex shaders: the colour alone, or with the mask's coordinates; a texture's, or with the mask's too. */
		constexpr uint32 PlainVertexShader = 16;
		constexpr uint32 MaskedVertexShader = 15;
		constexpr uint32 TexturedVertexShader = 19;
		constexpr uint32 MaskedTexturedVertexShader = 17;
		/** The pixel shaders: the colour; a texture times the colour (the mask's, without one of its own); with a mask. */
		constexpr uint32 ColourShader = 52;
		constexpr uint32 TextureShader = 57;
		constexpr uint32 OpaqueTextureShader = 55;
		constexpr uint32 MaskedTextureShader = 54;
		constexpr uint32 MaskedOpaqueTextureShader = 53;

		/** The addressing by the item's number: clamped, wrapped, mirrored. */
		constexpr std::array<ETextureAddress, 3> Addresses = {
			ETextureAddress::Clamp, ETextureAddress::Wrap, ETextureAddress::Mirror};

		ETextureAddress Address(int32 Number)
		{
			return Number >= 0 && Number < 3 ? Addresses[static_cast<std::size_t>(Number)] : ETextureAddress::Wrap;
		}

		/** Each rectangle, two opposite corners, as the four corners of a quad: the first's depth and colour for all. */
		std::vector<FShapeVertex> Quads(std::span<const FShapeVertex> Corners)
		{
			std::vector<FShapeVertex> Vertices;
			for (std::size_t Index = 0; Index + 1 < Corners.size(); Index += 2)
			{
				const FShapeVertex& A = Corners[Index];
				const FShapeVertex& B = Corners[Index + 1];
				const float Z = A.Position[2];
				Vertices.push_back({{A.Position[0], A.Position[1], Z}, A.Colour, {A.Texel[0], A.Texel[1]}});
				Vertices.push_back({{B.Position[0], A.Position[1], Z}, A.Colour, {B.Texel[0], A.Texel[1]}});
				Vertices.push_back({{B.Position[0], B.Position[1], Z}, A.Colour, {B.Texel[0], B.Texel[1]}});
				Vertices.push_back({{A.Position[0], B.Position[1], Z}, A.Colour, {A.Texel[0], B.Texel[1]}});
			}
			return Vertices;
		}
	}

	FShapeDraw DrawShape(const FShapeDrawItem& Item, const FDrawView& View)
	{
		FShapeDraw Draw;
		Draw.CullBack = (Item.Flags & ShapeDrawFlags::CullBack) != 0;
		Draw.Depth = {true, true,
			(Item.Flags & ShapeDrawFlags::DepthLess) != 0 ? EDepthCompare::Less : EDepthCompare::Always};
		Draw.Blend = BlendForShape(Item.Blend);
		Draw.Transform = ClipTransform(Item.World, View);
		Draw.Mask = Item.Mask;
		const bool Masked = Item.Mask.has_value();
		const bool Opaque = (Item.Flags & ShapeDrawFlags::OpaqueTexture) != 0;
		if (Item.Texture)
		{
			Draw.VertexShader = Masked ? MaskedTexturedVertexShader : TexturedVertexShader;
			Draw.PixelShader = Masked ? (Opaque ? MaskedOpaqueTextureShader : MaskedTextureShader)
				: (Opaque ? OpaqueTextureShader : TextureShader);
			Draw.Texture = Item.Texture;
			Draw.Sampler = {Address(Item.AddressU), Address(Item.AddressV), (Item.Flags & ShapeDrawFlags::Bilinear) != 0,
				(Item.Flags & ShapeDrawFlags::Normalized) == 0};
			Draw.TextureScale = std::array<float, 2>{1.0f, 1.0f};
		}
		else
		{
			Draw.VertexShader = Masked ? MaskedVertexShader : PlainVertexShader;
			Draw.PixelShader = Masked ? TextureShader : ColourShader;
		}

		switch (static_cast<EShapeKind>(Item.Kind))
		{
		case EShapeKind::Points:
			Draw.Primitive = EPrimitive::Points;
			break;
		case EShapeKind::Lines:
			Draw.Primitive = EPrimitive::Lines;
			break;
		case EShapeKind::LineStrip:
			Draw.Primitive = EPrimitive::LineStrip;
			break;
		case EShapeKind::Triangles:
			Draw.Primitive = EPrimitive::Triangles;
			break;
		case EShapeKind::TriangleStrip:
			Draw.Primitive = EPrimitive::TriangleStrip;
			break;
		case EShapeKind::TriangleFan:
			Draw.Primitive = EPrimitive::TriangleFan;
			break;
		case EShapeKind::Rectangles:
			Draw.Primitive = EPrimitive::Quads;
			Draw.Vertices = Quads(Item.Vertices);
			return Draw;
		case EShapeKind::Quads:
			Draw.Primitive = EPrimitive::Quads;
			break;
		default:
			return Draw;
		}
		Draw.Vertices.assign(Item.Vertices.begin(), Item.Vertices.end());
		return Draw;
	}
}
