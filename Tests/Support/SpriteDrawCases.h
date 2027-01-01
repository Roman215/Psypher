#pragma once

#include "Formats/SpriteAnimation.h"
#include "Foundation/Types.h"
#include "Presentation/SpriteDraw.h"
#include "Support/XorShift32.h"

#include <array>
#include <optional>
#include <vector>

namespace Psypher::Tests
{
	/**
	 * The sprites' draw cases, value for value in the order the oracle's script draws them, so both sides build the same
	 * case: an item, its four frames and their parts, the textures' sizes, the view.
	 */
	struct FSpriteDrawCase
	{
		static constexpr uint32 Seed = 0x53445257;
		static constexpr uint32 Count = 48;
		static constexpr uint32 TextureCount = 4;

		Presentation::FSpriteDrawItem Item;
		Presentation::FDrawView View;
		std::array<FSpriteFrame, 4> Frames{};
		std::vector<FSpritePart> Parts;
		std::array<Presentation::FTextureSize, TextureCount> Textures{};

		explicit FSpriteDrawCase(uint32 Index)
		{
			FXorShift32 Rng(Seed + Index * 0x9E3779B9u);
			const auto Floats = [&Rng](std::size_t Many, double Low, double High) {
				std::vector<float> Values;
				for (std::size_t Number = 0; Number < Many; ++Number)
				{
					Values.push_back(static_cast<float>(Low + (High - Low) * Rng.Below(10001) / 10000));
				}
				return Values;
			};
			const auto Bytes = [](uint32 Value) {
				return std::array<uint8, 4>{static_cast<uint8>(Value), static_cast<uint8>(Value >> 8),
					static_cast<uint8>(Value >> 16), static_cast<uint8>(Value >> 24)};
			};

			const float Scale = static_cast<float>(0.5 + Rng.Below(16) / 8.0);
			const std::vector<float> Angles = Floats(2, -1.0, 1.0);
			const double Far = Rng.Below(8) == 0 ? 2000.0 : 0.0;
			const std::vector<float> Place = Floats(2, -60.0, 60.0);
			const float Depth = static_cast<float>(Rng.Below(100) / 10.0);
			Item.World.Rows = {{{Scale, Angles[0], 0.0f, 0.0f}, {Angles[1], Scale, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f},
				{static_cast<float>(Far + Place[0]), static_cast<float>(Far + Place[1]), Depth, 1.0f}}};
			const std::vector<float> Clip = Floats(16, -2.0, 2.0);
			for (std::size_t Element = 0; Element < 16; ++Element)
			{
				View.Clip.Rows[Element / 4][Element % 4] = Clip[Element];
			}
			const bool Large = Rng.Below(2) != 0;
			View.Width = Large ? 1920.0f : 800.0f;
			View.Height = Large ? 1080.0f : 448.0f;
			View.Pixels.Rows = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, -1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f},
				{View.Width / 2, View.Height / 2, 0.0f, 1.0f}}};
			const std::vector<float> Corner = Floats(2, -100.0, 100.0);
			const std::vector<float> Size = Rng.Below(8) != 0 ? Floats(2, 0.0, 120.0) : Floats(2, 0.0, 2.0);
			Item.Extent = {Corner[0], Corner[1], static_cast<float>(static_cast<double>(Corner[0]) + Size[0]),
				static_cast<float>(static_cast<double>(Corner[1]) + Size[1])};

			constexpr std::array<uint8, 4> FrameFlags = {0, 0, 8, 0x10};
			constexpr std::array<uint16, 4> Layers = {0, 0, 1, 2};
			for (FSpriteFrame& Frame : Frames)
			{
				Frame.Parts = static_cast<uint16>(1 + Rng.Below(4));
				Frame.FirstPart = static_cast<uint32>(Parts.size());
				Frame.Flags = FrameFlags[Rng.Below(4)];
				for (uint32 Number = 0; Number < Frame.Parts; ++Number)
				{
					FSpritePart Part;
					for (const uint8 Bit : std::array<uint8, 6>{0x01, 0x02, 0x04, 0x08, 0x10, 0x20})
					{
						if (Rng.Below(5) == 0)
						{
							Part.Flags |= Bit;
						}
					}
					Part.Blend = static_cast<uint8>(Rng.Below(7));
					Part.Texture = static_cast<uint8>(Rng.Below(TextureCount));
					Part.Mask = Layers[Rng.Below(4)];
					Part.TextureCoordinates = static_cast<uint16>(Rng.Below(64));
					Part.Colours = static_cast<uint16>(Rng.Below(64));
					Part.Positions = static_cast<uint16>(Rng.Below(64));
					Parts.push_back(Part);
				}
			}
			for (std::size_t Number = 0; Number < 4; ++Number)
			{
				Item.Frames[Number] = &Frames[Number];
			}
			for (Presentation::FTextureSize& Texture : Textures)
			{
				Texture.Width = 8u << Rng.Below(5);
				Texture.Height = 8u << Rng.Below(5);
			}
			for (Presentation::FTextureReference& Second : Item.SecondPicture)
			{
				Second.Set = 1 + Rng.Below(2);
				Second.Index = static_cast<int32>(Rng.Below(TextureCount));
			}
			Item.Colour = Bytes(Rng.Next());
			for (uint8& Channel : Item.OtherColour)
			{
				Channel = static_cast<uint8>(Rng.Below(256));
			}
			const float T = static_cast<float>(Rng.Below(1001) / 1000.0);
			const float Squared = T * T;
			Item.Progress = {T, Squared, Squared * T};
			Item.HiddenLayers = Layers[Rng.Below(4)];
			constexpr std::array<uint8, 4> FogSwitches = {0, 0, 1, 2};
			Item.FogSwitch = FogSwitches[Rng.Below(4)];
			Item.FogAmount = static_cast<uint8>(Rng.Below(256));
			Item.FogBlend = static_cast<uint8>(Rng.Below(256));
			Item.FogColours = {Bytes(Rng.Next()), Bytes(Rng.Next())};
			Item.FogScale = static_cast<float>(Rng.Below(9) / 4.0);
			Item.FrameMode = Rng.Below(3);
			Item.Blend = static_cast<int32>(Rng.Below(8));
			Item.Flags = static_cast<uint8>(Rng.Below(256));
			Item.ToneSwitch = Rng.Below(3) == 0 ? 1 : 0;
			std::array<uint8, 48> Curves{};
			for (uint8& Byte : Curves)
			{
				Byte = static_cast<uint8>(Rng.Below(256));
			}
			for (std::size_t Curve = 0; Curve < 2; ++Curve)
			{
				for (std::size_t Point = 0; Point < 6; ++Point)
				{
					for (std::size_t Channel = 0; Channel < 4; ++Channel)
					{
						Item.ToneCurves[Curve].Points[Point][Channel] = Curves[8 * Point + 4 * Curve + Channel];
					}
				}
			}
			const std::vector<float> Strengths = Floats(2, 0.0, 1.0);
			Item.ToneCurves[0].Strength = Strengths[0];
			Item.ToneCurves[1].Strength = Strengths[1];
			Item.ToneCurves[0].Channels = static_cast<uint8>(Rng.Below(8));
			Item.ToneCurves[1].Channels = static_cast<uint8>(Rng.Below(8));
			Item.Grey = Rng.Below(3) == 0 ? static_cast<uint8>(Rng.Below(256)) : 0;
			Item.ColourPreset = static_cast<uint8>(Rng.Below(7));
			std::vector<float> Matrix = Floats(9, 0.0, 2.0);
			if (Rng.Below(8) == 0)
			{
				Matrix[0] = Matrix[1] = Matrix[2] = 0.0f;
			}
			for (std::size_t Element = 0; Element < 9; ++Element)
			{
				Item.ColourMatrix[Element / 3][Element % 3] = Matrix[Element];
			}
			const std::vector<float> Scales = Floats(3, 0.0, 2.0);
			Item.ColourScales = {Scales[0], Scales[1], Scales[2]};
			if (Rng.Below(3) == 0)
			{
				Presentation::FScreenMask Mask;
				Mask.Texture = {3, static_cast<int32>(Rng.Below(TextureCount))};
				const std::vector<float> Place2 = Floats(2, -1.0, 1.0);
				const std::vector<float> Size2 = Floats(2, 0.1, 2.0);
				Mask.X = Place2[0];
				Mask.Y = Place2[1];
				Mask.Width = Size2[0];
				Mask.Height = Size2[1];
				Item.Mask = Mask;
			}
		}
	};
}
