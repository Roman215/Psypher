#pragma once

#include "Foundation/Types.h"
#include "Presentation/TextDraw.h"
#include "Support/XorShift32.h"

#include <array>
#include <vector>

namespace Psypher::Tests
{
	/** Values drawn as the oracle's scripts draw them: floats on a grid of 10,000 steps, colours with a chosen alpha. */
	class FDrawCaseValues
	{
	public:
		explicit FDrawCaseValues(uint32 Seed) : Rng(Seed) {}

		uint32 Below(uint32 Limit) { return Rng.Below(Limit); }
		uint32 Next() { return Rng.Next(); }

		std::vector<float> Floats(std::size_t Many, double Low, double High)
		{
			std::vector<float> Values;
			for (std::size_t Number = 0; Number < Many; ++Number)
			{
				Values.push_back(static_cast<float>(Low + (High - Low) * Rng.Below(10001) / 10000));
			}
			return Values;
		}

		static std::array<uint8, 4> Bytes(uint32 Value)
		{
			return {static_cast<uint8>(Value), static_cast<uint8>(Value >> 8), static_cast<uint8>(Value >> 16),
				static_cast<uint8>(Value >> 24)};
		}

		/** A colour's four bytes, its alpha now and then none or whole. */
		std::array<uint8, 4> Colour()
		{
			const uint32 Value = Rng.Next();
			const std::array<uint32, 4> Alphas = {0, 0xFF, Value >> 24, Value >> 24};
			return Bytes((Value & 0xFFFFFF) | Alphas[Rng.Below(4)] << 24);
		}

		/** A world matrix: a scale, two shears and a place. */
		Simulation::FMatrix44 World()
		{
			const float Scale = static_cast<float>(0.5 + Rng.Below(16) / 8.0);
			const std::vector<float> Angles = Floats(2, -1.0, 1.0);
			const std::vector<float> Place = Floats(3, -100.0, 100.0);
			Simulation::FMatrix44 World;
			World.Rows = {{{Scale, Angles[0], 0.0f, 0.0f}, {Angles[1], Scale, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f},
				{Place[0], Place[1], Place[2], 1.0f}}};
			return World;
		}

		Simulation::FMatrix44 Matrix(double Low, double High)
		{
			const std::vector<float> Values = Floats(16, Low, High);
			Simulation::FMatrix44 Matrix;
			for (std::size_t Element = 0; Element < 16; ++Element)
			{
				Matrix.Rows[Element / 4][Element % 4] = Values[Element];
			}
			return Matrix;
		}

		/** A mask of the given texture set: its texture's index, its rectangle. */
		Presentation::FScreenMask Mask(uint32 Set)
		{
			Presentation::FScreenMask Mask;
			Mask.Texture = {Set, static_cast<int32>(Rng.Below(8))};
			const std::vector<float> Place = Floats(2, -1.0, 1.0);
			const std::vector<float> Size = Floats(2, 0.1, 2.0);
			Mask.X = Place[0];
			Mask.Y = Place[1];
			Mask.Width = Size[0];
			Mask.Height = Size[1];
			return Mask;
		}

	private:
		FXorShift32 Rng;
	};

	/** The text's draw cases, value for value in the order the oracle's script draws them. */
	struct FTextDrawCase
	{
		static constexpr uint32 Seed = 0x54445257;
		static constexpr uint32 Count = 40;
		static constexpr uint32 TextureCount = 4;
		/** The texture sets: the font's pages, the mask's. */
		static constexpr uint32 PictureSet = 0;
		static constexpr uint32 MaskSet = 1;

		Presentation::FTextDrawItem Item;
		Presentation::FDrawView View;
		std::vector<Presentation::FTextGlyph> Glyphs;

		explicit FTextDrawCase(uint32 Index)
		{
			FDrawCaseValues Values(Seed + Index * 0x9E3779B9u);
			Item.World = Values.World();
			View.Clip = Values.Matrix(-2.0, 2.0);
			Item.Blend = static_cast<int32>(Values.Below(4));
			Item.Colour = Values.Colour();
			if (Values.Below(8) != 0)
			{
				Item.Picture = PictureSet;
			}
			if (Values.Below(3) == 0)
			{
				Item.Mask = Values.Mask(MaskSet);
			}
			constexpr std::array<uint8, 4> Pages = {0, 0, 1, 3};
			const uint32 Many = Values.Below(7);
			for (uint32 Number = 0; Number < Many; ++Number)
			{
				Presentation::FTextGlyph Glyph;
				const std::vector<float> Corners = Values.Floats(8, -400.0, 400.0);
				const std::vector<float> Texels = Values.Floats(8, 0.0, 512.0);
				for (std::size_t Corner = 0; Corner < 4; ++Corner)
				{
					Glyph.Corners[Corner] = {Corners[2 * Corner], Corners[2 * Corner + 1]};
					Glyph.Texels[Corner] = {Texels[2 * Corner], Texels[2 * Corner + 1]};
				}
				Glyph.Colour = Values.Colour();
				Glyph.Page = Pages[Values.Below(4)];
				Glyph.Flags = static_cast<uint8>(Values.Below(8));
				Glyphs.push_back(Glyph);
			}
			Item.Glyphs = Glyphs;
		}

		FTextDrawCase(const FTextDrawCase&) = delete;
		FTextDrawCase& operator=(const FTextDrawCase&) = delete;
	};
}
