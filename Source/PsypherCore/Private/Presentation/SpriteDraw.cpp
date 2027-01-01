#include "Presentation/SpriteDraw.h"

#include "Simulation/Math/SingleFloat.h"

#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr float ByteScale = 0.003921569f;
		constexpr uint32 FogBit = 0x01;
		constexpr uint32 ColourMatrixBit = 0x02;
		constexpr uint32 GreyBit = 0x04;
		constexpr uint32 ToneBit = 0x08;
		constexpr uint32 TextureBit = 0x10;
		constexpr uint32 MaskedTextureBit = 0x20;

		/** The pixel shader by its features (fog, colour matrix, grey, tone curves, texture, masked texture). */
		constexpr std::array<uint32, 48> PixelShaders = {
			44, 32, 20, 8, 38, 26, 14, 2, 45, 33, 21, 9, 39, 27, 15, 3, 49, 37, 25, 13, 43, 31, 19, 7,
			47, 35, 23, 11, 41, 29, 17, 5, 48, 36, 24, 12, 42, 30, 18, 6, 46, 34, 22, 10, 40, 28, 16, 4,
		};
		constexpr uint32 UnknownFeaturesShader = 44;

		/** The vertex shaders by frame mode: textured with a mask, textured, untextured with a mask, untextured. */
		constexpr std::array<uint32, 3> MaskedTexturedShaders = {12, 9, 4};
		constexpr std::array<uint32, 3> TexturedShaders = {14, 10, 5};
		constexpr std::array<uint32, 3> MaskedShaders = {6, 7, 2};
		constexpr std::array<uint32, 3> PlainShaders = {11, 8, 3};
		constexpr uint32 UnknownModeShader = 11;

		/** The vertex shaders whose texture coordinates are scaled, and those that place the mask. */
		constexpr uint32 ScaledShaders = 1u << 4 | 1u << 5 | 1u << 9 | 1u << 10 | 1u << 12 | 1u << 14;
		constexpr uint32 MaskShaders = 1u << 2 | 1u << 4 | 1u << 6 | 1u << 7 | 1u << 9 | 1u << 12;

		/** The blend each part takes in place of its own when the sprite is opaque or separate, by the sprite's (1-5). */
		constexpr std::array<int32, 5> SeparateBlends = {1, 2, 0, 4, 5};
		/** Blends 1, 2, 4 and 5 (adding and subtracting): the tone curves apply, the fog is black unless asked. */
		constexpr uint32 AddingBlends = 0x36;

		/** The colour matrix's presets, rows R, G and B: each a permutation of the channels. */
		constexpr std::array<std::array<std::array<float, 3>, 3>, 5> ColourPresets = {{
			{{{1, 0, 0}, {0, 0, 1}, {0, 1, 0}}},
			{{{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}},
			{{{0, 0, 1}, {0, 1, 0}, {1, 0, 0}}},
			{{{0, 1, 0}, {1, 0, 0}, {0, 0, 1}}},
			{{{0, 1, 0}, {0, 0, 1}, {1, 0, 0}}},
		}};

		float ByteToUnit(uint8 Value) { return static_cast<float>(Value) * ByteScale; }

		bool InSet(uint32 Set, int32 Value) { return Value >= 0 && Value < 32 && (Set >> Value & 1) != 0; }

		/** The x86 processor's MINSS and MAXSS: the second operand whenever the comparison fails (a NaN among them). */
		float Minimum(float A, float B) { return A < B ? A : B; }
		float Maximum(float A, float B) { return A > B ? A : B; }

		struct FRange
		{
			float Low = 0.0f;
			float High = 0.0f;
		};

		/** The least and greatest of four values, taken as the game takes them (two, then the third, then the fourth). */
		FRange Span(float First, float Second, float Third, float Fourth)
		{
			FRange Range{Minimum(First, Second), Maximum(Second, First)};
			for (const float Next : {Third, Fourth})
			{
				if (Range.Low <= Next)
				{
					if (!(Next <= Range.High))
					{
						Range.High = Next;
					}
				}
				else
				{
					Range.Low = Next;
				}
			}
			return Range;
		}

		/** The integer the GPU's screen size reads as: the float truncated through a 64-bit integer to 32 bits. */
		float ScreenExtent(float Value)
		{
			return static_cast<float>(static_cast<uint32>(Simulation::TruncateToInt64(Value)));
		}

		int16 BoxEdge(float Value) { return static_cast<int16>(Simulation::TruncateToInt32(Value)); }

		std::array<float, 4> Unit(const std::array<uint8, 4>& Colour)
		{
			return {ByteToUnit(Colour[0]), ByteToUnit(Colour[1]), ByteToUnit(Colour[2]), ByteToUnit(Colour[3])};
		}

		/** A fog channel moved from the first colour toward the second by the blend, truncated and clamped to a byte. */
		uint8 FogChannel(uint8 From, uint8 To, float Blend)
		{
			const float Value = static_cast<float>(From) + Blend * (static_cast<float>(To) - static_cast<float>(From));
			const int32 Whole = static_cast<int32>(static_cast<uint32>(Simulation::TruncateToInt64(Value)));
			return Whole >= 0x100 ? 0xFF : Whole < 0 ? 0 : static_cast<uint8>(Whole);
		}

		struct FFog
		{
			bool On = false;
			float Amount = 0.0f;
			/** The fog's colour, and the colour parts of the adding blends take (black unless asked). */
			std::array<uint8, 3> Colour{};
			std::array<uint8, 3> AddingColour{};
		};

		FFog ComputeFog(const FSpriteDrawItem& Item)
		{
			FFog Fog;
			if (Item.FogSwitch != 1)
			{
				Fog.On = Item.FogSwitch != 0;
				return Fog;
			}
			const float Amount = static_cast<float>(Item.FogAmount);
			Fog.Amount = (Amount + static_cast<float>(Item.FogBlend) * (Amount * -ByteScale + 1.0f)) * Item.FogScale;
			Fog.On = 0.0f < Fog.Amount;
			if (!Fog.On)
			{
				return Fog;
			}
			const std::array<uint8, 4>& From = Item.FogColours[0];
			const std::array<uint8, 4>& To = Item.FogColours[1];
			if (Item.FogAmount == 0)
			{
				Fog.Colour = {To[0], To[1], To[2]};
			}
			else
			{
				const float Blend = static_cast<float>(Item.FogBlend) * ByteScale;
				Fog.Colour = {FogChannel(From[0], To[0], Blend), FogChannel(From[1], To[1], Blend),
					FogChannel(From[2], To[2], Blend)};
			}
			if ((Item.Flags & SpriteDrawFlags::FogOnAdding) != 0)
			{
				Fog.AddingColour = Fog.Colour;
			}
			return Fog;
		}

		std::array<float, 12> ComputeColourMatrix(const FSpriteDrawItem& Item)
		{
			const bool Preset = Item.ColourPreset >= 1 && Item.ColourPreset <= 5;
			const std::array<std::array<float, 3>, 3>& Rows =
				Preset ? ColourPresets[Item.ColourPreset - 1] : Item.ColourMatrix;
			const float Red = Rows[0][0] + Rows[0][1] + Rows[0][2];
			std::array<float, 3> Reciprocals = {1.0f, 1.0f, 1.0f};
			if (Red != 0.0f || std::isnan(Red))
			{
				Reciprocals = {1.0f / Red, 1.0f / (Rows[1][0] + Rows[1][1] + Rows[1][2]),
					1.0f / (Rows[2][0] + Rows[2][1] + Rows[2][2])};
			}
			std::array<float, 12> Buffer{};
			for (std::size_t Row = 0; Row < 3; ++Row)
			{
				Buffer[4 * Row] = Rows[Row][0];
				Buffer[4 * Row + 1] = Rows[Row][1];
				Buffer[4 * Row + 2] = Rows[Row][2];
				Buffer[4 * Row + 3] = Reciprocals[Row] * Item.ColourScales[Row];
			}
			return Buffer;
		}

		std::vector<float> ComputeTransform(const FSpriteDrawItem& Item, const FDrawView& View)
		{
			const std::array<float, 16> Clip = ClipTransform(Item.World, View);
			std::vector<float> Transform(Clip.begin(), Clip.end());
			const float T = Item.Progress[0];
			if (Item.FrameMode == 1)
			{
				Transform.push_back(T);
			}
			else if (Item.FrameMode == 2)
			{
				// The Catmull-Rom weights, in the game's order of operations.
				const float Squared = Item.Progress[1];
				const float HalfCubed = Item.Progress[2] * 0.5f;
				const float HalfT = T * 0.5f;
				const float ThreeHalvesCubed = Item.Progress[2] * 1.5f;
				Transform.push_back((Squared - HalfCubed) - HalfT);
				Transform.push_back(ThreeHalvesCubed + Squared * -2.5f + 1.0f);
				Transform.push_back(HalfT + ((Squared + Squared) - ThreeHalvesCubed));
				Transform.push_back(HalfCubed + Squared * -0.5f);
			}
			return Transform;
		}

		/** The part of a neighbouring frame drawn with the current one's: its own of the same number, or a fallback. */
		std::size_t PartOf(const FSpriteFrame& Frame, std::size_t Number, std::size_t Fallback)
		{
			return Number < Frame.Parts ? Frame.FirstPart + Number : Fallback;
		}
	}

	std::array<float, 64> ToneCurveConstants(const FToneCurves& Curves)
	{
		std::array<float, 64> Buffer{};
		for (std::size_t Curve = 0; Curve < 2; ++Curve)
		{
			const FSpriteToneCurve& Tone = Curves[Curve];
			std::array<std::array<float, 4>, 6> Points{};
			for (std::size_t Point = 0; Point < 6; ++Point)
			{
				Points[Point] = Unit(Tone.Points[Point]);
			}
			float* Out = Buffer.data() + 32 * Curve;
			for (std::size_t Channel = 0; Channel < 4; ++Channel)
			{
				Out[Channel] = Points[0][Channel];
				Out[4 + Channel] = Points[1][Channel];
				Out[8 + Channel] = Points[1][Channel] - Points[0][Channel];
				Out[12 + Channel] = Points[2][Channel] - Points[1][Channel];
				Out[16 + Channel] = Points[3][Channel];
				Out[20 + Channel] = Points[4][Channel] - Points[3][Channel];
				Out[24 + Channel] = Points[5][Channel] - Points[4][Channel];
			}
			for (std::size_t Channel = 0; Channel < 3; ++Channel)
			{
				Out[28 + Channel] = (Tone.Channels >> Channel & 1) != 0 ? 1.0f : 0.0f;
			}
			Out[31] = Tone.Strength;
		}
		return Buffer;
	}

	FSpriteDraw DrawSprite(const FSpriteDrawItem& Item, const FDrawView& View, std::span<const FSpritePart> Parts,
		const FTextureSizes& TextureSizes)
	{
		FSpriteDraw Draw;
		const Simulation::FMatrix44 ToPixels = Simulation::Multiply(Item.World, View.Pixels);
		const auto [X0, Y0, X1, Y1] = Item.Extent;
		const std::array<std::array<float, 2>, 4> Corners = {Simulation::TransformPoint(ToPixels, X0, Y0),
			Simulation::TransformPoint(ToPixels, X0, Y1), Simulation::TransformPoint(ToPixels, X1, Y0),
			Simulation::TransformPoint(ToPixels, X1, Y1)};
		const FRange Across = Span(Corners[0][0], Corners[1][0], Corners[2][0], Corners[3][0]);
		const float Width = ScreenExtent(View.Width);
		if (Width < Across.Low || Across.High < 0.0f)
		{
			return Draw;
		}
		const FRange Down = Span(Corners[0][1], Corners[1][1], Corners[2][1], Corners[3][1]);
		const float Height = ScreenExtent(View.Height);
		if (Height < Down.Low || Down.High < 0.0f)
		{
			return Draw;
		}
		const std::array<int16, 4> Box = {Across.Low <= 0.0f ? int16(0) : BoxEdge(Across.Low),
			Down.Low <= 0.0f ? int16(0) : BoxEdge(Down.Low), BoxEdge(Minimum(Across.High, Width)),
			BoxEdge(Minimum(Down.High, Height))};

		// Whether the parts go through a group buffer, and the blend they take otherwise.
		const uint8 Alpha = Item.Colour[3];
		int32 GroupBlend = Item.Blend;
		bool Grouped = true;
		int32 BlendOverride = 0;
		if ((Item.Flags & SpriteDrawFlags::AlwaysGroup) == 0)
		{
			const bool Separate = (Item.Flags & (SpriteDrawFlags::Separate | SpriteDrawFlags::SeparateAlso)) != 0;
			const uint32 Index = static_cast<uint32>(GroupBlend - 1);
			if (!Separate && Index < 5)
			{
				if (Alpha == 0xFF && (0x1Bu >> Index & 1) == 0)
				{
					Grouped = false;
					BlendOverride = SeparateBlends[Index];
				}
			}
			else if (!Separate)
			{
				Grouped = Alpha != 0xFF;
			}
			else
			{
				Grouped = false;
				BlendOverride = Index < 5 ? SeparateBlends[Index] : 0;
			}
		}

		uint32 Features = 0;
		std::optional<float> Grey;
		if (Item.Grey != 0)
		{
			Grey = ByteToUnit(Item.Grey);
			Features |= GreyBit;
		}
		std::optional<std::array<float, 12>> ColourMatrix;
		if ((Item.Flags & SpriteDrawFlags::ColourMatrix) != 0)
		{
			ColourMatrix = ComputeColourMatrix(Item);
			Features |= ColourMatrixBit;
		}
		std::optional<std::array<float, 64>> ToneCurves;
		const bool Tone = Item.ToneSwitch == 1;
		if (Tone)
		{
			ToneCurves = ToneCurveConstants(Item.ToneCurves);
			Features |= ToneBit;
		}

		const bool Buffered = Grouped && static_cast<int16>(Box[2] - Box[0]) > 3 && static_cast<int16>(Box[3] - Box[1]) > 3;
		uint8 MaterialAlpha = Alpha;
		if (Buffered)
		{
			MaterialAlpha = 0xFF;
			const uint32 Index = static_cast<uint32>(GroupBlend - 1);
			if (Index >= 5 && GroupBlend != 0 && GroupBlend != 6)
			{
				return Draw;
			}
			Draw.Group = FSpriteGroup{Index < 5, Box, Alpha, GroupBlend};
		}

		Draw.Visible = true;
		const FFog Fog = ComputeFog(Item);
		const std::vector<float> Transform = ComputeTransform(Item, View);
		const FSpriteFrame& Before = *Item.Frames[0];
		const FSpriteFrame& Current = *Item.Frames[1];
		const FSpriteFrame& Next = *Item.Frames[2];
		const FSpriteFrame& After = *Item.Frames[3];
		const bool Masked = Item.Mask.has_value();

		for (std::size_t Number = 0; Number < Current.Parts; ++Number)
		{
			const std::size_t Index = Current.FirstPart + Number;
			const FSpritePart& Part = Parts[Index];
			if ((Part.Flags & SpritePartFlags::Hidden) != 0 || (Part.Mask & Item.HiddenLayers) != 0)
			{
				continue;
			}
			const bool NoTint = (Part.Flags & SpritePartFlags::NoTint) != 0;
			const bool Untextured = (Part.Flags & SpritePartFlags::Untextured) != 0;
			const uint32 Fogged = NoTint || !Fog.On ? Features & ~FogBit : Features | FogBit;
			const uint32 Textured = Untextured ? Fogged & ~(TextureBit | MaskedTextureBit) : Fogged | TextureBit;
			Features = Textured & ~MaskedTextureBit;
			if (Masked)
			{
				Features = (Textured & TextureBit) == 0 ? Features | TextureBit
					: (Textured & ~(TextureBit | MaskedTextureBit)) | MaskedTextureBit;
			}
			int32 Blend = Part.Blend;
			if (!Untextured && Tone)
			{
				Features = InSet(AddingBlends, Blend) ? Features | ToneBit : Features & ~ToneBit;
			}
			if (BlendOverride != 0)
			{
				Blend = BlendOverride;
			}
			if (Blend == 6 && Alpha != 0xFF)
			{
				GroupBlend = 0;
			}

			FSpritePartDraw PartDraw;
			if ((Part.Flags & SpritePartFlags::WhiteTint) == 0 || (Current.Flags & 0x08) != 0)
			{
				if (NoTint || !Fog.On)
				{
					Features &= ~FogBit;
				}
				else
				{
					const std::array<uint8, 3>& Colour = InSet(AddingBlends, Blend) ? Fog.AddingColour : Fog.Colour;
					PartDraw.Fog = std::array<float, 4>{ByteToUnit(Colour[0]), ByteToUnit(Colour[1]),
						ByteToUnit(Colour[2]), Fog.Amount * ByteScale};
					Features |= FogBit;
				}
			}
			else
			{
				Features |= FogBit;
				PartDraw.Fog = std::array<float, 4>{1.0f, 1.0f, 1.0f, 1.0f};
			}
			const bool OwnColour = (Part.Flags & SpritePartFlags::KeyColourOnly) == 0 || (Current.Flags & 0x10) != 0;
			PartDraw.MaterialColour = OwnColour
				? Unit({Item.Colour[0], Item.Colour[1], Item.Colour[2], MaterialAlpha})
				: Unit({Item.OtherColour[0], Item.OtherColour[1], Item.OtherColour[2], MaterialAlpha});

			const std::array<uint32, 3>& Shaders = Untextured ? (Masked ? MaskedShaders : PlainShaders)
				: (Masked ? MaskedTexturedShaders : TexturedShaders);
			PartDraw.VertexShader = Item.FrameMode < 3 ? Shaders[Item.FrameMode] : UnknownModeShader;
			PartDraw.PixelShader = Features < PixelShaders.size() ? PixelShaders[Features] : UnknownFeaturesShader;

			if (!Untextured)
			{
				FTextureReference Texture{Item.Picture, Part.Texture};
				if ((Item.Flags & SpriteDrawFlags::SecondPicture) != 0 && Part.Texture < Item.SecondPicture.size())
				{
					Texture = Item.SecondPicture[Part.Texture];
				}
				PartDraw.Textures.push_back({0, Texture, (Part.Flags & SpritePartFlags::Bilinear) != 0});
				const FTextureSize Size = TextureSizes(Texture);
				PartDraw.TextureSize =
					std::array<float, 2>{static_cast<float>(Size.Width), static_cast<float>(Size.Height)};
			}
			if (Masked)
			{
				PartDraw.Textures.push_back({Untextured ? 0u : 1u, Item.Mask->Texture, false});
				PartDraw.MaskRectangle =
					std::array<float, 4>{Item.Mask->X, Item.Mask->Y, Item.Mask->Width, Item.Mask->Height};
				if (Blend == 6)
				{
					Blend = 0;
				}
			}
			PartDraw.Blend = Blend;

			// The constants the shaders read; the vertex shader takes the transform and the material colour always.
			PartDraw.Transform = Transform;
			if ((ScaledShaders >> PartDraw.VertexShader & 1) == 0)
			{
				PartDraw.TextureSize.reset();
			}
			if ((MaskShaders >> PartDraw.VertexShader & 1) == 0)
			{
				PartDraw.MaskRectangle.reset();
			}
			if ((Features & FogBit) == 0)
			{
				PartDraw.Fog.reset();
			}
			if ((Features & ColourMatrixBit) != 0)
			{
				PartDraw.ColourMatrix = ColourMatrix;
			}
			if ((Features & GreyBit) != 0)
			{
				PartDraw.Grey = Grey;
			}
			if ((Features & ToneBit) != 0)
			{
				PartDraw.ToneCurves = ToneCurves;
			}

			// The animation's own records as the vertex streams: positions and colours of each pose, the coordinates.
			const std::size_t NextIndex = PartOf(Next, Number, Index);
			const auto Stream = [&](ESpriteStream Table, std::size_t Record) {
				const FSpritePart& Source = Parts[Record];
				const uint16 Value = Table == ESpriteStream::Positions ? Source.Positions
					: Table == ESpriteStream::Colours ? Source.Colours : Source.TextureCoordinates;
				PartDraw.Streams.push_back({Table, Value});
			};
			if (Item.FrameMode == 1)
			{
				Stream(ESpriteStream::Positions, Index);
				Stream(ESpriteStream::Positions, NextIndex);
				Stream(ESpriteStream::Colours, Index);
				Stream(ESpriteStream::Colours, NextIndex);
			}
			else if (Item.FrameMode == 2)
			{
				const std::size_t BeforeIndex = PartOf(Before, Number, Index);
				const std::size_t AfterIndex = PartOf(After, Number, NextIndex);
				for (const ESpriteStream Table : {ESpriteStream::Positions, ESpriteStream::Colours})
				{
					Stream(Table, BeforeIndex);
					Stream(Table, Index);
					Stream(Table, NextIndex);
					Stream(Table, AfterIndex);
				}
			}
			else
			{
				Stream(ESpriteStream::Positions, Index);
				Stream(ESpriteStream::Colours, Index);
			}
			if ((Features & (TextureBit | MaskedTextureBit)) != 0)
			{
				Stream(ESpriteStream::TextureCoordinates, Index);
			}
			Draw.Parts.push_back(std::move(PartDraw));
		}
		if (Draw.Group)
		{
			Draw.Group->Blend = GroupBlend;
		}
		return Draw;
	}
}
