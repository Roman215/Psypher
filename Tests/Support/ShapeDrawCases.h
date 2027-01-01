#pragma once

#include "Foundation/Types.h"
#include "Presentation/ShapeDraw.h"
#include "Support/TextDrawCases.h"

#include <array>
#include <vector>

namespace Psypher::Tests
{
	/** The shapes' draw cases, value for value in the order the oracle's script draws them. */
	struct FShapeDrawCase
	{
		static constexpr uint32 Seed = 0x50445257;
		static constexpr uint32 Count = 48;
		static constexpr uint32 TextureCount = 4;
		/** The texture sets: the shape's texture's, the mask's. */
		static constexpr uint32 TextureSet = 0;
		static constexpr uint32 MaskSet = 1;

		Presentation::FShapeDrawItem Item;
		Presentation::FDrawView View;
		std::vector<Presentation::FShapeVertex> Vertices;

		explicit FShapeDrawCase(uint32 Index)
		{
			FDrawCaseValues Values(Seed + Index * 0x9E3779B9u);
			Item.World = Values.World();
			View.Clip = Values.Matrix(-2.0, 2.0);
			Item.Kind = Values.Below(9);
			Item.Blend = static_cast<int32>(Values.Below(4));
			Item.AddressU = static_cast<int32>(Values.Below(4));
			Item.AddressV = static_cast<int32>(Values.Below(4));
			for (const uint32 Bit : std::array<uint32, 5>{0x01, 0x02, 0x04, 0x08, 0x20})
			{
				if (Values.Below(3) == 0)
				{
					Item.Flags |= Bit;
				}
			}
			const bool Rectangles = Item.Kind == static_cast<uint32>(Presentation::EShapeKind::Rectangles);
			const uint32 Many = Rectangles ? 2 * Values.Below(4) : Values.Below(7);
			for (uint32 Number = 0; Number < Many; ++Number)
			{
				Presentation::FShapeVertex Vertex;
				const std::vector<float> Position = Values.Floats(3, -200.0, 200.0);
				Vertex.Position = {Position[0], Position[1], Position[2]};
				Vertex.Colour = FDrawCaseValues::Bytes(Values.Next());
				const std::vector<float> Texel = Values.Floats(2, 0.0, 256.0);
				Vertex.Texel = {Texel[0], Texel[1]};
				Vertices.push_back(Vertex);
			}
			Item.Vertices = Vertices;
			if (Values.Below(3) != 0)
			{
				Item.Texture = Presentation::FTextureReference{TextureSet, static_cast<int32>(Values.Below(8))};
			}
			if (Values.Below(3) == 0)
			{
				Item.Mask = Values.Mask(MaskSet);
			}
		}

		FShapeDrawCase(const FShapeDrawCase&) = delete;
		FShapeDrawCase& operator=(const FShapeDrawCase&) = delete;
	};
}
