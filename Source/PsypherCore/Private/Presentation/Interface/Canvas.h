#pragma once

#include "Formats/Texture.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

namespace Psypher::Presentation
{
	struct FCanvasPoint
	{
		float X = 0.0f, Y = 0.0f;
	};
	using FCanvasColour = std::array<float, 3>;

	inline float Length(float X, float Y) { return std::sqrt(X * X + Y * Y); }

	/** How far a point lies from a line between two, and how far along that it is nearest, of 1. */
	inline std::pair<float, float> ToSegment(FCanvasPoint At, FCanvasPoint A, FCanvasPoint B)
	{
		const float X = B.X - A.X, Y = B.Y - A.Y, Long = X * X + Y * Y;
		const float Along = Long == 0.0f ? 0.0f : std::clamp(((At.X - A.X) * X + (At.Y - A.Y) * Y) / Long, 0.0f, 1.0f);
		return {Length(At.X - A.X - Along * X, At.Y - A.Y - Along * Y), Along};
	}

	/** A picture of the port's own as it is drawn: from its top left, in units, one thing over another. */
	class FCanvas
	{
	public:
		/** Its pixels to a unit. */
		static constexpr float Density = 2.0f;

		/** `Bare`: the colour of what stays clear, which shows at the edges as it is drawn between its pixels. */
		FCanvas(float InWidth, float InHeight, FCanvasColour InBare = {})
			: Width(static_cast<int32>(std::ceil(InWidth * Density))), Height(static_cast<int32>(std::ceil(InHeight * Density))),
			Bare(InBare), Pixels(static_cast<std::size_t>(Width * Height))
		{
		}

		/** How much of a pixel is covered by what begins so far from its middle. */
		static float CoverOf(float Away) { return std::clamp(0.5f - Away * Density, 0.0f, 1.0f); }
		static FCanvasPoint MiddleOf(int32 Column, int32 Row)
		{
			return {(static_cast<float>(Column) + 0.5f) / Density, (static_cast<float>(Row) + 0.5f) / Density};
		}

		/** Laid over what is there: how much of each pixel, by its middle and its number, and in which colour. */
		template <typename FCover, typename FShade>
		void Lay(const FCover& CoverAt, const FShade& ColourAt)
		{
			for (int32 Row = 0; Row < Height; ++Row)
			{
				for (int32 Column = 0; Column < Width; ++Column)
				{
					const FCanvasPoint At = MiddleOf(Column, Row);
					const std::size_t Number = static_cast<std::size_t>(Row * Width + Column);
					const float Cover = CoverAt(At, Number);
					if (Cover <= 0.0f)
					{
						continue;
					}
					const FCanvasColour Laid = ColourAt(At);
					FPixel& Pixel = Pixels[Number];
					const float Alpha = Cover + Pixel.Alpha * (1.0f - Cover);
					for (std::size_t Part = 0; Part < Pixel.Colour.size(); ++Part)
					{
						Pixel.Colour[Part] = (Laid[Part] * Cover + Pixel.Colour[Part] * Pixel.Alpha * (1.0f - Cover)) / Alpha;
					}
					Pixel.Alpha = Alpha;
				}
			}
		}

		/** What lies within a distance painted, its colour changing from its top to its bottom. */
		template <typename FDistance>
		void Paint(const FDistance& To, FCanvasColour Above, FCanvasColour Below, float Top, float Bottom)
		{
			Lay([&To](FCanvasPoint At, std::size_t) { return CoverOf(To(At)); }, [&](FCanvasPoint At)
			{
				const float Down = std::clamp((At.Y - Top) / (Bottom - Top), 0.0f, 1.0f);
				FCanvasColour Between{};
				for (std::size_t Part = 0; Part < Between.size(); ++Part) { Between[Part] = Above[Part] + (Below[Part] - Above[Part]) * Down; }
				return Between;
			});
		}
		template <typename FDistance>
		void Paint(const FDistance& To, FCanvasColour Colour) { Paint(To, Colour, Colour, 0.0f, 1.0f); }

		std::array<uint8, 4> At(int32 Column, int32 Row) const
		{
			const FPixel& Pixel = Pixels[static_cast<std::size_t>(Row * Width + Column)];
			const FCanvasColour& Colour = Pixel.Alpha == 0.0f ? Bare : Pixel.Colour;
			const auto Byte = [](float Value) { return static_cast<uint8>(std::lround(std::clamp(Value, 0.0f, 255.0f))); };
			return {Byte(Colour[0]), Byte(Colour[1]), Byte(Colour[2]), Byte(Pixel.Alpha * 255.0f)};
		}

		/** All of it, for a set of a scene's pictures. */
		FTexture Texture() const
		{
			FTexture Made;
			Made.Format = ETextureFormat::Rgba8;
			Made.Width = static_cast<uint32>(Width);
			Made.Height = static_cast<uint32>(Height);
			std::vector<uint8>& Bytes = Made.Levels.emplace_back();
			Bytes.reserve(Pixels.size() * 4);
			for (int32 Row = 0; Row < Height; ++Row)
			{
				for (int32 Column = 0; Column < Width; ++Column)
				{
					const std::array<uint8, 4> Pixel = At(Column, Row);
					Bytes.insert(Bytes.end(), Pixel.begin(), Pixel.end());
				}
			}
			return Made;
		}

		int32 Width, Height;

	private:
		struct FPixel
		{
			FCanvasColour Colour{};
			float Alpha = 0.0f;
		};
		FCanvasColour Bare;
		std::vector<FPixel> Pixels;
	};
}
