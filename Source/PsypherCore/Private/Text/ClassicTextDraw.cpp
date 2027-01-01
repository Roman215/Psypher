#include "Text/ClassicText.h"

namespace Psypher
{
	namespace
	{
		/** The screen's and the boxes' layers, drawn where they are put, and the centred layer, from the screen's
		 * centre (the layers' numbers less 43, as bits). */
		constexpr uint32 ScreenLayers = 0x1381FFF;
		constexpr int16 FirstLayer = 0x2B;
		constexpr uint32 CentredLayer = 0x12;
		constexpr float CentreX = -300.0f;
		constexpr float CentreY = -224.0f;
		/** Below this the text's width is taken as none, and never squeezed. */
		constexpr float NoWidth = 1.1920929e-07f;
		/** The clock of a text shown whole. */
		constexpr int32 WholeClock = 255;
		constexpr float Opaque = 255.0f;
		/** A bold letter's first stroke: up and right by half a unit, at 200/255 of its alpha. */
		constexpr float BoldShift = 0.5f;
		constexpr float BoldAlpha = 200.0f;
		/** An italic letter's slant, of its width. */
		constexpr float Slant = 0.25f;
		/** An icon's sprite: its scale at size 11, and where it sits in its glyph's box, of its width and height. */
		constexpr float IconScale = 0.8f;
		constexpr float IconAcross = 0.1f;
		constexpr float IconDown = 0.15f;
		constexpr float LastIconAcross = -0.05f;
		constexpr float LastIconDown = 0.1f;
		constexpr float BaseSize = 11.0f;

		uint8 AlphaAt(const FClassicGlyph& Glyph, int32 Clock)
		{
			if (Clock < Glyph.Start)
			{
				return 0;
			}
			if (Glyph.Fade > 0 && Glyph.Start + Glyph.Fade > Clock)
			{
				return static_cast<uint8>(static_cast<int32>(
					(static_cast<float>(Clock - Glyph.Start) / static_cast<float>(Glyph.Fade)) * Opaque));
			}
			return 255;
		}

		/** The pop's move at a moment of a glyph's appearing, or none once it has popped. */
		const FClassicPopStep* PopAt(const FClassicGlyph& Glyph, int32 Clock, std::span<const FClassicPopStep> Pop)
		{
			int32 Until = Glyph.Start;
			for (const FClassicPopStep& Step : Pop)
			{
				Until += Step.Steps;
				if (Clock < Until)
				{
					return &Step;
				}
			}
			return nullptr;
		}

		void AddStrokes(FClassicTextFrame& Frame, const FClassicGlyph& Glyph, int32 Clock, uint8 Alpha, float Fading,
			const std::array<uint8, 4>& BoxColour, const FClassicTextDrawing& Drawing, const FClassicTextSettings& Settings)
		{
			const FGlyphTable& Font = *Settings.Font;
			const uint32 Cell = Glyph.Glyph->Cell;
			const uint32 PerPage = static_cast<uint32>(Font.Columns) * Font.Rows;
			const uint32 InPage = Cell % PerPage;
			const float Left = static_cast<float>(InPage % Font.Columns * Font.CellWidth) + 1.0f;
			const float Top = static_cast<float>(InPage / Font.Columns * Font.CellHeight) + 1.0f;
			const float Right = (static_cast<float>(Font.CellWidth) + Left) + -2.0f;
			const float Bottom = (static_cast<float>(Font.CellHeight) + Top) + -2.0f;
			const float X = Glyph.X;
			const float Y = Glyph.Y;
			const float FarX = X + Glyph.Width;
			const float FarY = Y + Glyph.Height;
			const bool bItalic = (Glyph.Flags & EClassicGlyphFlags::Italic) != 0;
			const float Shear = Glyph.Width * Slant;
			// The original's italic moves the bottom left corner left and the others right: the bottom right too.
			const std::array<float, 8> Corners = bItalic
				? std::array<float, 8>{X + Shear, Y, X - Shear, FarY, FarX + Shear, FarY, FarX + Shear, Y}
				: std::array<float, 8>{X, Y, X, FarY, FarX, FarY, FarX, Y};
			const std::array<float, 8> Texels = {Left, Top, Left, Bottom, Right, Bottom, Right, Top};
			const FClassicPopStep* Pop = (Glyph.Flags & EClassicGlyphFlags::Pop) != 0
				? PopAt(Glyph, Clock, Settings.Tables->Pop) : nullptr;
			const bool bOwnColour = (Glyph.Flags & EClassicGlyphFlags::OwnColour) != 0 && Drawing.Copy == 0;
			const std::array<uint8, 4>& Colour = bOwnColour ? Glyph.Colour : BoxColour;

			for (int32 Stroke = (Glyph.Flags & EClassicGlyphFlags::Bold) != 0 ? 1 : 0; Stroke >= 0; --Stroke)
			{
				const float Shift = static_cast<float>(Stroke) * BoldShift;
				FClassicQuad& Quad = Frame.Quads.emplace_back();
				Quad.Page = static_cast<uint8>(Cell / PerPage);
				for (std::size_t Corner = 0; Corner < 4; ++Corner)
				{
					float CornerX = Corners[Corner * 2];
					float CornerY = Corners[Corner * 2 + 1];
					if (Stroke == 1)
					{
						CornerX = Shift + CornerX;
						CornerY = CornerY - Shift;
					}
					if (Pop != nullptr)
					{
						CornerX = CornerX + Pop->Across;
						CornerY = CornerY - Pop->Up;
					}
					Quad.Corners[Corner * 2] = CornerX;
					Quad.Corners[Corner * 2 + 1] = CornerY;
				}
				Quad.TexCoords = Texels;
				int32 Shown = static_cast<int32>((static_cast<float>(Colour[3] * Alpha) * Fading) / Opaque);
				if (Stroke == 1)
				{
					Shown = static_cast<int32>((static_cast<float>(static_cast<uint8>(Shown)) / Opaque) * BoldAlpha);
				}
				Quad.Colour = {Colour[0], Colour[1], Colour[2], static_cast<uint8>(Shown)};
			}
		}
	}

	FClassicTextFrame DrawClassicText(const FClassicTextLayout& Text, const FClassicTextPlacement& Placement,
		FClassicTextBox* Box, const FClassicTextDrawing& Drawing, const FClassicTextSettings& Settings)
	{
		FClassicTextFrame Frame;
		int32 Clock = Placement.bShownWhole ? WholeClock : 0;
		uint32 BoxFlags = 0;
		int16 Layer = Drawing.Layer;
		float Fading = 1.0f;
		std::array<uint8, 4> BoxColour = {255, 255, 255, 255};
		if (Box != nullptr)
		{
			BoxFlags = Box->Flags;
			Layer = Box->Layer;
			Clock = Placement.bShownWhole ? WholeClock : Box->Clock;
			BoxColour = Box->Colour;
			if ((BoxFlags & EClassicTextBoxFlags::FadingOut) != 0)
			{
				uint16 Left = Box->FadeLeft;
				if (Drawing.Copy == 0 && Left != 0)
				{
					Box->FadeLeft = --Left;
				}
				if (Left == Drawing.Copy)
				{
					if (Drawing.Copy == 0)
					{
						Box->Flags = BoxFlags | EClassicTextBoxFlags::FadedOut;
					}
					return Frame;
				}
				Fading = static_cast<float>(static_cast<uint16>(Left - Drawing.Copy)) / static_cast<float>(Box->FadeSteps);
			}
		}
		if (Text.Glyphs.empty() || Settings.Font == nullptr || Settings.Tables == nullptr)
		{
			Frame.Result = EClassicTextResult::NothingLaidOut;
			return Frame;
		}

		const std::size_t Count = Text.Glyphs.size();
		std::size_t Visible = 0;
		int32 QuadCount = 0;
		for (; Visible < Count; ++Visible)
		{
			const FClassicGlyph& Glyph = Text.Glyphs[Visible];
			if (Clock < Glyph.Start || AlphaAt(Glyph, Clock) == 0)
			{
				break;
			}
			if (Glyph.Icon < 0)
			{
				QuadCount += (Glyph.Flags & EClassicGlyphFlags::Bold) != 0 ? 2 : 1;
			}
		}
		bool bFinished = QuadCount > 0 && Visible >= Count;

		const float Width = Text.Width;
		const float Magnitude = 0.0f > Width ? -Width : Width;
		if (!(NoWidth > Magnitude) && Width > Placement.MaxWidth)
		{
			Frame.Scale = Placement.MaxWidth / Width;
		}

		if (Visible > 0)
		{
			const uint32 Kind = static_cast<uint32>(Layer - FirstLayer);
			const float X = Drawing.X + Placement.OffsetX;
			const float Y = Drawing.Y + Placement.OffsetY;
			const bool bCentred = Kind == CentredLayer;
			Frame.X = bCentred ? X + CentreX : X;
			Frame.Y = bCentred ? Y + CentreY : Y;
			Frame.bOnStage = !bCentred && !(Kind < 32 && (ScreenLayers >> Kind & 1) != 0);

			Frame.Quads.reserve(static_cast<std::size_t>(QuadCount));
			for (std::size_t Index = 0; Index < Visible; ++Index)
			{
				const FClassicGlyph& Glyph = Text.Glyphs[Index];
				const uint8 Alpha = AlphaAt(Glyph, Clock);
				if (Glyph.Icon >= 0)
				{
					FClassicIconFrame& Icon = Frame.Icons.emplace_back();
					const FClassicIcon* Entry = FindClassicIcon(Glyph.Icon, Settings);
					Icon.Glyph = static_cast<int32>(Index);
					Icon.Animation = Entry != nullptr ? Entry->Animation : 0;
					Icon.Time = static_cast<float>(Clock);
					Icon.Scale = (static_cast<float>(Glyph.Size) / BaseSize) * IconScale;
					Icon.Alpha = static_cast<uint8>(static_cast<int32>(static_cast<float>(Alpha) * Fading));
					continue;
				}
				if (Glyph.Glyph == nullptr)
				{
					// A glyph the layout never reached: the original stops here and draws nothing.
					return FClassicTextFrame{};
				}
				AddStrokes(Frame, Glyph, Clock, Alpha, Fading, BoxColour, Drawing, Settings);
				if (bFinished && (Alpha != 255 || ((Glyph.Flags & EClassicGlyphFlags::Pop) != 0
					&& Clock < static_cast<uint16>(Glyph.Start + ClassicPopLength(Settings.Tables->Pop)))))
				{
					bFinished = false;
				}
			}
			Frame.bDrawn = true;

			if (Drawing.Copy == 0)
			{
				const uint16 LastAnimation = Settings.Tables->Icons.empty() ? 0 : Settings.Tables->Icons.back().Animation;
				for (FClassicIconFrame& Icon : Frame.Icons)
				{
					const FClassicGlyph& Glyph = Text.Glyphs[static_cast<std::size_t>(Icon.Glyph)];
					const bool bLast = Icon.Animation == LastAnimation;
					Icon.bPlaced = true;
					Icon.X = (Frame.X + Glyph.X) + Glyph.Width * (bLast ? LastIconAcross : IconAcross);
					Icon.Y = (Frame.Y + Glyph.Y) + Glyph.Height * (bLast ? LastIconDown : IconDown);
				}
			}
		}

		if (Drawing.Copy == 0 && Box != nullptr)
		{
			Box->Flags = (bFinished ? EClassicTextBoxFlags::Finished : 0) | BoxFlags;
			if ((Box->Flags & EClassicTextBoxFlags::Finished) == 0)
			{
				Clock += (BoxFlags & EClassicTextBoxFlags::Held) != 0 ? 0 : Drawing.Step;
			}
			Box->Clock = Clock;
		}
		Frame.Result = QuadCount;
		return Frame;
	}
}
