#include "Presentation/TextDraw.h"

#include "Simulation/Math/SingleFloat.h"

namespace Psypher::Presentation
{
	FTextGlyph RevealedGlyph(const FGlyphQuad& Quad, float Clock, std::array<float, 2> Offset)
	{
		FTextGlyph Glyph;
		Glyph.Colour = Quad.Colour;
		Glyph.Page = Quad.Page;
		Glyph.Flags = Quad.Kind;
		const int32 Elapsed = Simulation::TruncateToInt32(Clock - static_cast<float>(Quad.Start));
		if (Elapsed < 0) { Glyph.Colour[3] = 0; }
		else if (Elapsed < Quad.Fade)
		{
			Glyph.Colour[3] = static_cast<uint8>((static_cast<float>(Elapsed) / Quad.Fade) * Glyph.Colour[3]);
		}
		constexpr std::array<std::array<float, 2>, 6> Pop{{{-2, -2}, {-2, -2}, {2, 2}, {-2, 2}, {-2, 2}, {1, -1}}};
		const bool bPops = (Quad.Reveal & EGlyphQuadReveal::Pop) && Elapsed >= 3 && Elapsed <= 8;
		for (std::size_t Corner = 0; Corner < 4; ++Corner)
		{
			float X = Quad.Corners[2 * Corner], Y = Quad.Corners[2 * Corner + 1];
			if (bPops)
			{
				X += Pop[static_cast<std::size_t>(Elapsed - 3)][0];
				Y += Pop[static_cast<std::size_t>(Elapsed - 3)][1];
			}
			Glyph.Corners[Corner] = {Offset[0] + X, Offset[1] + Y};
			Glyph.Texels[Corner] = {Quad.TexCoords[2 * Corner], Quad.TexCoords[2 * Corner + 1]};
		}
		return Glyph;
	}

	namespace
	{
		constexpr float ByteScale = 0.003921569f;

		/** The vertex and pixel shaders: a texture times the colour, and the mask's texture too. */
		constexpr uint32 MaskedShader = 0;
		constexpr uint32 PlainShader = 1;

		/** Two bytes' product over 255, as a byte. */
		uint8 Product(uint8 A, uint8 B) { return static_cast<uint8>(static_cast<uint32>(A) * B / 0xFF); }
	}

	FTextDraw DrawText(const FTextDrawItem& Item, const FDrawView& View)
	{
		FTextDraw Draw;
		if (!Item.Picture)
		{
			return Draw;
		}
		Draw.Visible = true;
		Draw.Blend = BlendForText(Item.Blend);
		Draw.VertexShader = Item.Mask ? MaskedShader : PlainShader;
		Draw.PixelShader = Draw.VertexShader;
		Draw.Transform = ClipTransform(Item.World, View);
		Draw.Mask = Item.Mask;
		for (const FTextGlyph& Glyph : Item.Glyphs)
		{
			if ((Glyph.Flags & TextGlyphFlags::Hidden) != 0)
			{
				continue;
			}
			const uint8 Alpha = Product(Item.Colour[3], Glyph.Colour[3]);
			if (Alpha == 0)
			{
				continue;
			}
			const std::array<float, 4> Colour = {static_cast<float>(Product(Item.Colour[0], Glyph.Colour[0])) * ByteScale,
				static_cast<float>(Product(Item.Colour[1], Glyph.Colour[1])) * ByteScale,
				static_cast<float>(Product(Item.Colour[2], Glyph.Colour[2])) * ByteScale,
				static_cast<float>(Alpha) * ByteScale};
			FTextQuad Quad;
			Quad.Texture = {*Item.Picture, Glyph.Page};
			for (std::size_t Corner = 0; Corner < 4; ++Corner)
			{
				Quad.Vertices[Corner] = {Glyph.Corners[Corner], Colour, Glyph.Texels[Corner]};
			}
			Draw.Quads.push_back(Quad);
		}
		return Draw;
	}
}
