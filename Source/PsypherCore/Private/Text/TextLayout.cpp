#include "Text/TextLayout.h"

#include "Simulation/Math/TableSine.h"
#include "Text/TextDecoding.h"
#include "Text/TextMarkup.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr float DegreesToRadians = 0.017453292f;
		constexpr float ShownWhole = 65535.0f;

		/** A value made positive as the game makes it: negated when below zero, a negative zero kept. */
		float Magnitude(float Value)
		{
			return Value < 0.0f ? -Value : Value;
		}

		/** A glyph's quad before it is stored: its corners as the game keeps them (top left, top right, bottom left, bottom
		 * right) and its texture's corners. */
		struct FCorners
		{
			std::array<float, 8> Points = {};
			float U0 = 0.0f, V0 = 0.0f, U1 = 0.0f, V1 = 0.0f;
		};

		/** The ideographic space, which advances without a quad: its bytes in the text's encoding at Position. */
		bool IsIdeographicSpace(const std::string& Text, int32 Position, ETextDecoding Decoding)
		{
			const auto Byte = [&](int32 Offset) { return TextDecoding::ByteAt(Text, static_cast<int64>(Position) + Offset); };
			if (Decoding == ETextDecoding::Utf8)
			{
				return Byte(0) == 0xE3 && Byte(1) == 0x80 && Byte(2) == 0x80;
			}
			return Byte(0) == 0x81 && Byte(1) == '@';
		}

		/** Letters from ! to ~ (and the space) as their full-width forms; the full stop kept when asked. */
		uint16 FullWidthOf(uint16 Character, uint32 Flags)
		{
			const bool bAscii = static_cast<uint16>(Character - 0x20) <= 0x5F;
			const bool bKeptStop = Character == '.' && (Flags & ETextFlags::KeepFullStop) != 0;
			return bAscii && !bKeptStop ? static_cast<uint16>(Character - 0x120) : Character;
		}

		class FLayoutRun
		{
		public:
			FLayoutRun(std::string& InText, const FTextSettings& InSettings) : Text(InText), Settings(InSettings), Font(*InSettings.Layout) {}

			FTextLayout Run();

		private:
			void NewLine();
			void PlaceCode(int32 Index);
			void Place(int32 Index, bool bVisible, int32 Icon);
			bool PlaceGlyph(FGlyphQuad& Quad, FCorners& Corners, const FCharacterPlacement* Placement);
			void Store(const FGlyphQuad& Quad, const FCorners& Corners);
			void MeasureLine();

			std::string& Text;
			const FTextSettings& Settings;
			const FGlyphTable& Font;
			FTextLayout Layout;
			FTextStyle Style;

			float StartX = 0.0f;
			float StartY = 0.0f;
			float LineHeight = 0.0f;
			float CellAdvance = 0.0f;
			float CellWidth = 0.0f;
			float CellHeight = 0.0f;
			float PadAcross = 0.0f;
			bool bCellPlacement = false;

			int32 Position = 0;
			float LineScale = 0.0f;
			float Trailing = 0.0f;
			float Advance = 0.0f;
			/** The icons placed so far. */
			uint8 IconCount = 0;
			bool bLineStart = true;
		};

		FTextLayout FLayoutRun::Run()
		{
			Layout.LineWidths.push_back(0.0f);
			const uint8 Pad = Font.PadAcross;
			PadAcross = static_cast<float>(Pad);
			bCellPlacement = (Settings.Flags & ETextFlags::CellPlacement) != 0;
			StartX = bCellPlacement ? -1.0f : -1.0f - PadAcross;
			StartY = bCellPlacement ? -1.0f : -1.0f - static_cast<float>(Font.PadDown);
			LineHeight = static_cast<float>(static_cast<uint8>(Font.CellHeight - 2 - Font.PadDown * 2));
			CellAdvance = static_cast<float>(static_cast<uint8>(Font.CellWidth - 2 - Pad * 2));
			CellWidth = static_cast<float>(Font.CellWidth);
			CellHeight = static_cast<float>(Font.CellHeight);
			Style = Settings.Style;
			Style.PenX = StartX;
			Style.PenY = StartY;

			while (static_cast<std::size_t>(Position) < Text.size())
			{
				const int32 Index = Position;
				const uint8 Byte = static_cast<uint8>(Text[static_cast<std::size_t>(Index)]);
				if (Byte == '\n')
				{
					NewLine();
				}
				else if (Byte == ' ')
				{
					if (Settings.WrapWidth != 0.0f && Style.PenX - StartX > Settings.WrapWidth)
					{
						Text[static_cast<std::size_t>(Index)] = '\n';
						NewLine();
					}
					else
					{
						Place(Index, true, -1);
					}
				}
				else if (Byte == '@' && (Settings.Flags & ETextFlags::NoMarkup) == 0)
				{
					PlaceCode(Index);
				}
				else if (Byte != '\r')
				{
					Place(Index, !IsIdeographicSpace(Text, Index, Settings.Decoding), -1);
				}
				++Position;
			}

			float Widest = 0.0f;
			for (const float Width : Layout.LineWidths)
			{
				if (Widest < Width)
				{
					Widest = Width;
				}
			}
			Layout.Width = Widest;
			Layout.Height = Magnitude(LineHeight + Style.PenY + Style.LineGap - StartY);
			Layout.RevealClock = (Settings.Flags & ETextFlags::StartRevealed) != 0 ? ShownWhole : 0.0f;
			return std::move(Layout);
		}

		void FLayoutRun::NewLine()
		{
			if (LineScale == 0.0f)
			{
				LineScale = Style.ScaleY;
			}
			const float Drop = LineScale * LineHeight;
			LineScale = 0.0f;
			Style.PenY = Drop + Style.LineGap + Style.PenY;
			Layout.LineWidths.back() = Layout.LineWidths.back() - Trailing;
			Layout.LineWidths.push_back(0.0f);
			Style.PenX = StartX;
			Trailing = 0.0f;
			bLineStart = true;
			MeasureLine();
		}

		void FLayoutRun::PlaceCode(int32 Index)
		{
			Position = Index + 1;
			const TextMarkup::FCode Code = TextMarkup::ReadCode(Text, Position, Style, Settings.Style, LineScale, Settings.Palette,
				Settings.Icons);
			if (Code.bLiteralAt || Code.Icon >= 0)
			{
				Place(Index, true, Code.Icon);
			}
			else
			{
				MeasureLine();
			}
		}

		void FLayoutRun::MeasureLine()
		{
			Layout.LineWidths.back() = Magnitude(Style.PenX - StartX);
		}

		/**
		 * Places what the text has at Index: a glyph (decoded from Position, which a literal @'s code has moved onto its
		 * second @), or an icon's place. A glyph the font lacks takes neither a quad nor room.
		 */
		void FLayoutRun::Place(int32 Index, bool bVisible, int32 Icon)
		{
			const float RevealEnd = static_cast<float>(static_cast<uint32>(Style.Start) + Style.Fade);
			if (Layout.RevealEnd < RevealEnd)
			{
				Layout.RevealEnd = RevealEnd;
			}
			const FCharacterPlacement* Placement = Index >= 0 && static_cast<std::size_t>(Index) < Settings.Placements.size()
				? &Settings.Placements[static_cast<std::size_t>(Index)] : nullptr;

			FGlyphQuad Quad;
			Quad.Kind = (Style.Flags & ETextStyleFlags::Bold) != 0 ? EGlyphQuadKind::Bold : 0;
			Quad.Character = 0xFFFF;
			Quad.PenX = Style.PenX;
			Quad.PenY = Style.PenY;
			Quad.Colour = Style.Colour;
			Quad.ScaleX = Style.ScaleX;
			Quad.ScaleY = Style.ScaleY;
			Quad.Reveal = (Style.Flags & ETextStyleFlags::Pop) != 0 ? EGlyphQuadReveal::Pop : 0;
			Quad.Fade = Style.Fade;
			Quad.Start = Style.Start;
			Quad.Mark = Style.Mark;
			Quad.Line = static_cast<int16>(Layout.LineWidths.size() - 1);
			Advance = CellAdvance;

			FCorners Corners;
			if (Icon < 0)
			{
				if (!PlaceGlyph(Quad, Corners, Placement))
				{
					return;
				}
			}
			else
			{
				// An icon's quad is empty: its picture is drawn at the pen. One the text has not leaves a cell.
				Trailing = 0.0f;
				if (static_cast<std::size_t>(Icon) < Settings.Icons.size())
				{
					Quad.Kind |= EGlyphQuadKind::Icon;
					Quad.Reveal |= EGlyphQuadReveal::Icon;
					Quad.IconSlot = IconCount++;
					Quad.Icon = static_cast<uint16>(Icon);
					Advance = std::max(Settings.Icons[static_cast<std::size_t>(Icon)].Width, CellAdvance) * Style.ScaleX * Style.IconScale;
				}
			}

			if (bVisible)
			{
				Store(Quad, Corners);
				if ((Style.Flags & ETextStyleFlags::Bold) != 0)
				{
					for (int32 Stroke = 0; Stroke < Style.BoldStrokes; ++Stroke)
					{
						Corners.Points[0] = Corners.Points[0] + 1.0f;
						Corners.Points[2] = Corners.Points[2] + 1.0f;
						Corners.Points[4] = Corners.Points[4] + 1.0f;
						Corners.Points[6] = Corners.Points[6] + 1.0f;
						Store(Quad, Corners);
					}
				}
			}

			Trailing = Trailing + Style.Spacing;
			Style.PenX = Trailing + Advance + Style.PenX;
			if (Placement)
			{
				Style.PenX = Style.PenX + (Settings.bPlacementsDown ? Placement->Y : Placement->X);
			}
			if ((Style.Flags & ETextStyleFlags::SameStart) == 0)
			{
				Style.Start = static_cast<uint16>(Style.Start + Style.Step);
			}
			bLineStart = false;
			MeasureLine();
		}

		bool FLayoutRun::PlaceGlyph(FGlyphQuad& Quad, FCorners& Corners, const FCharacterPlacement* Placement)
		{
			uint16 Character = TextDecoding::DecodeCharacter(Text, Position, Settings.Decoding, Settings.ShiftJis);
			if ((Style.Flags & ETextStyleFlags::FullWidth) != 0)
			{
				Character = FullWidthOf(Character, Settings.Flags);
			}
			if (Character < 0x100)
			{
				Advance = (Settings.Flags & ETextFlags::FullCellLatin) != 0 ? CellAdvance : CellAdvance * 0.5f;
			}
			const FGlyph* Glyph = Font.Find(Character);
			if (!Glyph)
			{
				return false;
			}
			Trailing = 0.0f;
			if ((Settings.Flags & ETextFlags::Proportional) != 0)
			{
				if (!bCellPlacement)
				{
					const float Offset = static_cast<float>(Glyph->Offset);
					Advance = static_cast<float>(Glyph->Width) + Offset;
					Trailing = Style.Kerning - Offset;
				}
				else
				{
					const float Offset = static_cast<float>(static_cast<int16>(Simulation::TruncateToInt32(static_cast<float>(Glyph->Offset) - PadAcross)));
					Advance = static_cast<float>(Glyph->Width) + Offset;
					if (!bLineStart)
					{
						Trailing = Style.Kerning - Offset;
					}
				}
			}

			Quad.Character = Character;
			// The class's own scale and offsets of a character: 1, and 0 across and down, for every text of the game.
			const float CharacterScale = 1.0f;
			const float CharacterX = 0.0f;
			const float CharacterY = 0.0f;
			float ScaleY = CharacterScale * Style.ScaleY;
			float ScaleX = CharacterScale * Style.ScaleX * Settings.WidthFactor;
			if (Placement)
			{
				ScaleY = ScaleY * Placement->ScaleY;
				ScaleX = ScaleX * Placement->ScaleX;
				Trailing = Trailing * Placement->ScaleX;
			}
			if (bCellPlacement)
			{
				Trailing = ScaleX * Trailing;
			}

			const FGlyphTable& Grid = Settings.Drawing ? *Settings.Drawing : Font;
			const uint32 CellsPerPage = static_cast<uint32>(Grid.Rows) * Grid.Columns;
			const uint32 InPage = Glyph->Cell % CellsPerPage;
			Quad.Page = static_cast<uint8>(Glyph->Cell / CellsPerPage);
			const float GridWidth = static_cast<float>(Grid.CellWidth);
			const float GridHeight = static_cast<float>(Grid.CellHeight);
			Corners.U0 = GridWidth * static_cast<float>(static_cast<int32>(InPage % Grid.Columns)) + 1.0f;
			Corners.V0 = GridHeight * static_cast<float>(static_cast<int32>(InPage / Grid.Columns)) + 1.0f;
			Corners.U1 = GridWidth + Corners.U0;
			Corners.V1 = GridHeight + Corners.V0;
			if (Settings.bTrimCells)
			{
				Corners.U1 = Corners.U1 + -2.0f;
				Corners.V1 = Corners.V1 + -2.0f;
			}

			const float Height = CellHeight * ScaleY;
			float HalfWidth = CellWidth * ScaleX * 0.5f;
			const float HalfHeight = Height * 0.5f;
			std::array<float, 8>& P = Corners.Points;
			P = {-HalfWidth, -HalfHeight, HalfWidth, -HalfHeight, -HalfWidth, HalfHeight, HalfWidth, HalfHeight};
			if (Placement)
			{
				const float Turn = Placement->TurnDegrees * DegreesToRadians;
				for (std::size_t Corner = 0; Corner < 8; Corner += 2)
				{
					Simulation::TurnPoint(Settings.QuarterSine, Turn, P[Corner], P[Corner + 1]);
				}
			}
			if ((Style.Flags & ETextStyleFlags::Italic) != 0)
			{
				const float Lean = Height * Simulation::TableSine(Settings.QuarterSine, Style.Slant);
				P[0] = Lean + P[0];
				P[2] = Lean + P[2];
			}

			const float Left = Trailing + Style.PenX;
			const float Middle = LineHeight * 0.5f + Style.PenY;
			if (bCellPlacement)
			{
				HalfWidth = ScaleX * CellAdvance * 0.5f;
			}
			const float CentreY = CharacterY * ScaleY + Middle + static_cast<float>(Glyph->Rise) * ScaleY;
			const float CentreX = HalfWidth + CharacterX * ScaleX + Left;
			for (std::size_t Corner = 0; Corner < 8; Corner += 2)
			{
				P[Corner] = CentreX + P[Corner];
				P[Corner + 1] = CentreY + P[Corner + 1];
			}
			if (Placement)
			{
				for (std::size_t Corner = 0; Corner < 8; Corner += 2)
				{
					P[Corner] = Placement->X + P[Corner];
					P[Corner + 1] = Placement->Y + P[Corner + 1];
				}
			}
			Advance = ScaleX * Advance;
			return true;
		}

		void FLayoutRun::Store(const FGlyphQuad& Quad, const FCorners& Corners)
		{
			FGlyphQuad& Stored = Layout.Quads.emplace_back(Quad);
			const std::array<float, 8>& P = Corners.Points;
			Stored.Corners = {P[0], P[1], P[2], P[3], P[6], P[7], P[4], P[5]};
			Stored.TexCoords = {Corners.U0, Corners.V0, Corners.U1, Corners.V0, Corners.U1, Corners.V1, Corners.U0, Corners.V1};
		}
	}

	FTextLayout LayOutText(std::string& Text, const FTextSettings& Settings)
	{
		if (Text.empty())
		{
			return {};
		}
		if (!Settings.Layout)
		{
			FTextLayout Empty;
			Empty.LineWidths.push_back(0.0f);
			return Empty;
		}
		return FLayoutRun(Text, Settings).Run();
	}
}
