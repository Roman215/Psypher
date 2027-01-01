#include "Text/ClassicText.h"

#include "Text/TextDecoding.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		using TextDecoding::ByteAt;

		/** The letters' line height and an icon's width are for size 11 of a 24-unit letter. */
		constexpr float BaseSize = 11.0f;
		constexpr float LineUnit = 24.0f;
		/** A letter's size is its cell's, times this, in elevenths. */
		constexpr float CellScale = 0.5454f;
		/** How many arguments a code's parentheses keep. */
		constexpr std::size_t ArgumentCount = 16;
		/** The steps of the reveal's clock between letters are halved. */
		constexpr float StepScale = 0.5f;

		bool IsLetterCode(uint8 Code)
		{
			return Code == 'e' || Code == 'E';
		}

		/** The codes the counting knows written out (@x(...)), and whether their parentheses are skipped. */
		enum class ECounted : uint8
		{
			Unknown,
			Plain,
			WithArguments,
		};

		ECounted CountedWrittenOut(uint8 Code)
		{
			switch (Code)
			{
			case '#': case '$': case 'E': case 'M': case 'X': case 'Y': case 'Z': case 'a': case 'c': case 'e': case 'f':
			case 's': case 't': case 'w': case 'x': case 'y':
				return ECounted::WithArguments;
			case 'C': case 'F': case 'b': case 'i':
				return ECounted::Plain;
			default:
				return ECounted::Unknown;
			}
		}

		/** The bytes a code written as bytes (*x...) takes, or -1 for one the counting does not know. */
		int32 CountedBytes(uint8 Code, bool bRestore)
		{
			switch (Code)
			{
			case 'F': case 'b': case 'i':
				return 0;
			case 'X': case 'Y': case 's': case 't': case 'w': case 'x': case 'y':
				return bRestore ? 0 : 1;
			case 'c':
				return bRestore ? 0 : 3;
			case 'f':
				return bRestore ? 0 : 2;
			default:
				return -1;
			}
		}

		/** The index just past the parenthesis that closes one at Open, or -1 when the text ends first. */
		int32 PastClosing(const std::string& Text, int32 Open)
		{
			for (int32 Index = Open + 1; static_cast<std::size_t>(Index) < Text.size(); ++Index)
			{
				if (Text[static_cast<std::size_t>(Index)] == ')')
				{
					return Index + 1;
				}
			}
			return -1;
		}

		class FLayout
		{
		public:
			FLayout(const std::string& InText, const FClassicTextStyle& InStyle, const FClassicTextSettings& InSettings)
				: Text(InText), Style(InStyle), Settings(InSettings)
				, Tables(InSettings.Tables != nullptr ? *InSettings.Tables : NoTables)
			{
			}

			FClassicTextLayout Run();

		private:
			/** What a code did: carry on, emit the glyph of a code (an icon or a letter of @e), or stop. */
			enum class EStep : uint8
			{
				Next,
				Emit,
				Stop,
			};

			/** What emitting a glyph did. */
			enum class EEmitted : uint8
			{
				Placed,
				NoSuchLetter,
				Faulted,
			};

			bool ReadArguments(int32 Open, int32& Length);
			EStep ReadCode(uint8 Code, bool bRestore, int32& After, int32& Emitted);
			EEmitted Emit(int32 Code, uint16 Character);
			/** Whether a glyph was placed; if not, the layout's result says why. */
			bool Placed(EEmitted Emitted);
			void Place(FClassicGlyph& Glyph) const;
			void BreakLine();
			void Finish();
			void Centre();
			void CentreLine(std::size_t First, std::size_t Last);

			static inline const FClassicTextTables NoTables;

			const std::string& Text;
			const FClassicTextStyle& Style;
			const FClassicTextSettings& Settings;
			const FClassicTextTables& Tables;
			FClassicTextLayout Out;

			int32 Index = 0;
			std::size_t Next = 0;
			/** Codes are being written out, their arguments in parentheses; set by @, cleared by any /code. */
			bool bWrittenOut = false;
			std::array<int32, ArgumentCount> Arguments = {};
			int32 LastArgument = 0;

			float PenX = 0.0f;
			float PenY = 0.0f;
			float Spacing = 0.0f;
			float LineGap = 0.0f;
			float LineWidth = 0.0f;
			float WidestLine = 0.0f;
			/** The tallest letter so far, of any line. */
			float LineHeight = 0.0f;
			float Height = 0.0f;
			float Clock = 0.0f;

			uint32 Flags = 0;
			uint8 Size = 11;
			std::array<uint8, 4> Colour = {255, 255, 255, 255};
			bool bOwnColour = false;
			int32 Step = 0;
			uint16 Fade = 0;
			bool bSameStart = false;
			bool bCentred = false;
			bool bLineStarts = false;
			int32 LatestEnd = 0;
			int32 SameStartEnd = 0;
		};

		bool FLayout::ReadArguments(int32 Open, int32& Length)
		{
			int32 Count = 0;
			uint32 Value = 0;
			bool bNegative = false;
			for (int32 Offset = 0;; ++Offset)
			{
				const int32 Position = Open + 1 + Offset;
				if (static_cast<std::size_t>(Position) >= Text.size())
				{
					return false;
				}
				const uint8 Byte = static_cast<uint8>(Text[static_cast<std::size_t>(Position)]);
				if (Byte >= 0x80)
				{
					continue;
				}
				if (Byte >= '0' && Byte <= '9')
				{
					Value = Value * 10 + (Byte - '0');
					continue;
				}
				if (Byte == ')' || Byte == ',')
				{
					const int32 Argument = bNegative ? -static_cast<int32>(Value) : static_cast<int32>(Value);
					if (static_cast<std::size_t>(Count) < ArgumentCount)
					{
						Arguments[static_cast<std::size_t>(Count)] = Argument;
					}
					if (Byte == ')')
					{
						LastArgument = Count;
						Length = Offset + 2;
						return true;
					}
					++Count;
					Value = 0;
					bNegative = false;
				}
				else if (Byte == '-')
				{
					bNegative = true;
				}
			}
		}

		void FLayout::Place(FClassicGlyph& Glyph) const
		{
			const FGlyphTable& Font = *Settings.Font;
			const float Factor = ((Glyph.Scale * CellScale) / BaseSize) * static_cast<float>(Glyph.Size);
			// The cell less the border of a texel all round that the letter's texture leaves out, as the PS4 draws it;
			// the PS3 stretches the texture over the whole cell, a difference too small to see.
			const uint8 LetterWidth = static_cast<uint8>(Font.CellWidth - 2 - 2 * Font.PadAcross);
			const uint8 LetterHeight = static_cast<uint8>(Font.CellHeight - 2 - 2 * Font.PadDown);
			Glyph.X = Factor * static_cast<float>(-static_cast<int32>(Glyph.Glyph->Offset)) + PenX;
			Glyph.Width = Settings.WidthFactor * (Factor * static_cast<float>(LetterWidth));
			Glyph.Y = Factor * (static_cast<float>(Glyph.Glyph->Rise) + Settings.Lower) + PenY;
			Glyph.Height = Factor * static_cast<float>(LetterHeight);
			Glyph.Advance = Settings.WidthFactor * (static_cast<float>(Glyph.Glyph->Width) * Factor);
		}

		FLayout::EEmitted FLayout::Emit(int32 Code, uint16 Character)
		{
			if (Next >= Out.Glyphs.size())
			{
				return EEmitted::Faulted;
			}
			FClassicGlyph& Glyph = Out.Glyphs[Next];
			Glyph.Flags = static_cast<uint8>(Flags) | (bOwnColour ? EClassicGlyphFlags::OwnColour : 0);
			Glyph.Size = Size;
			Glyph.Colour = Colour;
			if (Code >= 0 && Code < 100)
			{
				// A letter of @e: up to 15 its cell is set, but it has no glyph and the original's placing faults.
				return Code > 15 ? EEmitted::NoSuchLetter : EEmitted::Faulted;
			}
			if (Code >= 100)
			{
				Glyph.Flags |= EClassicGlyphFlags::Icon;
				Glyph.Icon = Code - 100;
				Character = ' ';
			}
			Glyph.Character = Character;
			Glyph.Glyph = Settings.Font->Find(Character);
			Glyph.Page = 0;
			Glyph.Cell = 0;
			if (Glyph.Glyph == nullptr)
			{
				return EEmitted::Faulted;
			}
			Place(Glyph);
			if (Glyph.Icon >= 0)
			{
				Glyph.X = PenX;
				Glyph.Y = PenY;
			}
			++Next;
			Out.Strokes = static_cast<uint16>(Out.Strokes + 1 + ((Glyph.Flags & EClassicGlyphFlags::Bold) >> 2));

			const FClassicIcon* Icon = Glyph.Icon >= 0 ? FindClassicIcon(Glyph.Icon, Settings) : nullptr;
			const float IconWidth = Icon != nullptr ? Icon->Width : 0.0f;
			const float Advance = Glyph.Icon >= 0 ? (IconWidth / BaseSize) * static_cast<float>(Glyph.Size) : Glyph.Advance;
			const float Pitch = Advance + Spacing;
			const float Tall = ((LineUnit * Glyph.Scale) / BaseSize) * static_cast<float>(Glyph.Size);
			const float Width = LineWidth > 0.0f ? LineWidth + Pitch : Advance;
			Glyph.Start = static_cast<uint16>(static_cast<int32>(Clock));
			if (bSameStart)
			{
				Glyph.Fade = 0;
			}
			else
			{
				const float End = Clock + static_cast<float>(static_cast<int16>(Fade));
				Glyph.Fade = static_cast<int16>(Fade);
				if (End > static_cast<float>(LatestEnd))
				{
					LatestEnd = static_cast<int32>(End);
				}
				Clock = Clock + (1.0f * StepScale) * static_cast<float>(Step);
			}
			if (bLineStarts)
			{
				Glyph.Flags |= EClassicGlyphFlags::LineStart;
				bLineStarts = false;
			}
			LineWidth = Width;
			PenX = PenX + Pitch;
			LineHeight = Tall > LineHeight ? Tall : LineHeight;
			return EEmitted::Placed;
		}

		bool FLayout::Placed(EEmitted Emitted)
		{
			if (Emitted == EEmitted::NoSuchLetter)
			{
				Out.Result = EClassicTextResult::NoSuchLetter;
			}
			Out.bFaulted = Emitted == EEmitted::Faulted;
			return Emitted == EEmitted::Placed;
		}

		FLayout::EStep FLayout::ReadCode(uint8 Code, bool bRestore, int32& After, int32& Emitted)
		{
			const int32 First = Arguments[0];
			switch (Code)
			{
			case '#':
				Emitted = First + 100;
				return EStep::Emit;
			case 'e': case 'E':
				Emitted = First;
				return EStep::Emit;
			case '$':
				Out.Mark = First;
				return EStep::Next;
			case 'C':
				bCentred = !bRestore;
				return EStep::Next;
			case 'F':
				bSameStart = !bRestore;
				if (bRestore)
				{
					Flags = 0;
				}
				else
				{
					Flags |= EClassicGlyphFlags::Pop;
					SameStartEnd = LatestEnd;
				}
				return EStep::Next;
			case 'M':
			{
				if (bRestore)
				{
					Step = Style.Step;
					Fade = static_cast<uint16>(Style.Fade);
					return EStep::Next;
				}
				const std::size_t Tempo = static_cast<uint32>(First) <= Tables.Tempos.size() - 1 ? static_cast<std::size_t>(First) : 0;
				Step = Tables.Tempos[Tempo][0];
				Fade = Tables.Tempos[Tempo][1];
				return EStep::Next;
			}
			case 'X':
				PenX = PenX + static_cast<float>(bWrittenOut ? First : static_cast<int8>(ByteAt(Text, After++)));
				return EStep::Next;
			case 'Y':
				if (bWrittenOut)
				{
					PenY = PenY + static_cast<float>(First);
				}
				else
				{
					PenY = PenY - static_cast<float>(static_cast<int8>(ByteAt(Text, After++)));
				}
				return EStep::Next;
			case 'Z':
				PenX = static_cast<float>(First);
				return EStep::Next;
			case 'a':
				if (bWrittenOut)
				{
					Step = bRestore ? Style.Step : First;
					Fade = bRestore ? static_cast<uint16>(Style.Fade) : static_cast<uint16>(Arguments[1]);
				}
				return EStep::Next;
			case 'b':
				Flags = bRestore ? 0 : Flags | EClassicGlyphFlags::Bold;
				return EStep::Next;
			case 'i':
				Flags = bRestore ? 0 : Flags | EClassicGlyphFlags::Italic;
				return EStep::Next;
			case 'c':
				if (bRestore)
				{
					Colour = {255, 255, 255, 255};
					bOwnColour = false;
					return EStep::Next;
				}
				bOwnColour = true;
				if (!bWrittenOut)
				{
					Colour = {ByteAt(Text, After), ByteAt(Text, After + 1), ByteAt(Text, After + 2), 255};
					After += 3;
				}
				else if (LastArgument == 2)
				{
					Colour = {static_cast<uint8>(First), static_cast<uint8>(Arguments[1]), static_cast<uint8>(Arguments[2]), 255};
				}
				else
				{
					const std::size_t Entry = static_cast<uint32>(First) <= Tables.Palette.size() - 1 ? static_cast<std::size_t>(First) : 0;
					Colour = Tables.Palette[Entry];
				}
				return EStep::Next;
			case 'f':
				if (bRestore)
				{
					Fade = static_cast<uint16>(Style.Fade);
				}
				else if (bWrittenOut)
				{
					Fade = static_cast<uint16>(First);
				}
				else
				{
					Fade = static_cast<uint16>(ByteAt(Text, After) | ByteAt(Text, After + 1) << 8);
					After += 2;
				}
				return EStep::Next;
			case 's':
				if (bRestore)
				{
					Size = Style.Size;
				}
				else if (bWrittenOut)
				{
					const uint64 Entry = static_cast<uint64>(static_cast<int64>(First));
					Size = Tables.Sizes[Entry <= Tables.Sizes.size() - 1 ? static_cast<std::size_t>(Entry) : 0];
				}
				else
				{
					Size = ByteAt(Text, After++);
				}
				return EStep::Next;
			case 't':
				if (bRestore)
				{
					Step = Style.Step;
				}
				else
				{
					Step = bWrittenOut ? First : ByteAt(Text, After++);
				}
				return EStep::Next;
			case 'w':
				Clock = Clock + static_cast<float>(bWrittenOut ? First : static_cast<int32>(ByteAt(Text, After++)));
				return EStep::Next;
			case 'x':
				if (bRestore)
				{
					Spacing = Style.Spacing;
				}
				else
				{
					Spacing = Spacing + static_cast<float>(bWrittenOut ? First : static_cast<int8>(ByteAt(Text, After++)));
				}
				return EStep::Next;
			case 'y':
				if (bRestore)
				{
					LineGap = Style.LineGap;
				}
				else
				{
					LineGap = LineGap + static_cast<float>(bWrittenOut ? First : static_cast<int8>(ByteAt(Text, After++)));
				}
				return EStep::Next;
			default:
				Out.Result = EClassicTextResult::UnknownCode;
				return EStep::Stop;
			}
		}

		void FLayout::BreakLine()
		{
			const float Below = LineHeight + LineGap;
			const float NewHeight = Height > 0.0f ? Height + Below : LineHeight;
			bLineStarts = true;
			PenY = PenY + Below;
			WidestLine = LineWidth > WidestLine ? LineWidth : WidestLine;
			LineWidth = 0.0f;
			Clock = Clock + 0.0f;
			PenX = 0.0f;
			Height = NewHeight;
		}

		void FLayout::CentreLine(std::size_t First, std::size_t Last)
		{
			std::vector<FClassicGlyph>& Glyphs = Out.Glyphs;
			const float Start = Glyphs[First].X;
			const float Width = (Glyphs[Last].X + Glyphs[Last].Advance) - Start;
			if (Width < Out.Width)
			{
				const float Shift = (Out.Width - Width) * 0.5f;
				for (std::size_t Glyph = First; Glyph <= Last; ++Glyph)
				{
					Glyphs[Glyph].X = Shift + Glyphs[Glyph].X;
				}
			}
		}

		void FLayout::Centre()
		{
			// Every glyph counted is walked, those the layout never reached too (at 0, without width).
			const std::size_t Count = Out.Glyphs.size();
			std::size_t LineFirst = 0;
			for (std::size_t Glyph = 0; Glyph < Count; ++Glyph)
			{
				if ((Out.Glyphs[Glyph].Flags & EClassicGlyphFlags::LineStart) == 0)
				{
					continue;
				}
				if (LineFirst < Glyph)
				{
					CentreLine(LineFirst, Glyph - 1);
				}
				LineFirst = Glyph;
			}
			CentreLine(LineFirst, Count - 1);
		}

		void FLayout::Finish()
		{
			Out.Width = LineWidth > WidestLine ? LineWidth : WidestLine;
			float Total = Height;
			if (LineHeight > 0.0f)
			{
				Total = Height > 0.0f ? Height + (LineHeight + LineGap) : LineHeight;
			}
			Out.Height = Total;
			Out.RevealEnd = std::max(SameStartEnd + ClassicPopLength(Tables.Pop), LatestEnd);
			if (bCentred && !Out.Glyphs.empty())
			{
				Centre();
			}
			Out.Result = Index;
		}

		FClassicTextLayout FLayout::Run()
		{
			const std::optional<int32> Counted = CountClassicLetters(Text, false);
			if (!Counted)
			{
				Out.bFaulted = true;
				return Out;
			}
			const int32 Count = *Counted;
			if (Count <= 0)
			{
				Out.Result = Count;
				return Out;
			}
			FClassicGlyph Blank;
			Blank.Scale = Style.Scale;
			Out.Glyphs.assign(static_cast<std::size_t>(Count), Blank);
			if (Settings.Font == nullptr || Settings.Tables == nullptr)
			{
				Out.bFaulted = true;
				return Out;
			}

			Spacing = Style.Spacing;
			LineGap = Style.LineGap;
			Flags = Style.Flags;
			Size = Style.Size;
			Step = Style.Step;
			Fade = static_cast<uint16>(Style.Fade);
			bCentred = Style.bCentred;

			for (;;)
			{
				uint8 Byte = ByteAt(Text, Index);
				if (Byte == 0)
				{
					Finish();
					return Out;
				}
				if (Byte >= 0x80)
				{
					int32 Last = Index;
					const uint16 Character = TextDecoding::DecodeCharacter(Text, Last, ETextDecoding::Utf8, nullptr);
					if (!Placed(Emit(-1, Character)))
					{
						return Out;
					}
					Index = Last + 1;
					continue;
				}
				if (Byte == '\\' && ByteAt(Text, Index + 1) == 'n')
				{
					++Index;
					Byte = '\n';
				}

				if (Byte == '@')
				{
					bWrittenOut = true;
				}
				if ((Byte == '@' || Byte == '*') && ByteAt(Text, Index + 1) != Byte)
				{
					uint8 Code = ByteAt(Text, Index + 1);
					int32 After = Index + 2;
					const bool bRestore = Code == '/';
					if (bRestore)
					{
						Code = ByteAt(Text, Index + 2);
						After = Index + 3;
					}
					Arguments.fill(0);
					LastArgument = 0;
					int32 Length = 0;
					if (!bRestore && bWrittenOut && ByteAt(Text, After) == '(' && !ReadArguments(After, Length))
					{
						Out.bFaulted = true;
						return Out;
					}
					int32 Emitted = -1;
					const EStep Read = ReadCode(Code, bRestore, After, Emitted);
					if (Read == EStep::Stop)
					{
						return Out;
					}
					Index = After + (bWrittenOut ? Length : 0);
					if (bRestore)
					{
						bWrittenOut = false;
					}
					if (Read == EStep::Next || Emitted < 0)
					{
						continue;
					}
					if (!Placed(Emit(Emitted, 0)))
					{
						return Out;
					}
					continue;
				}
				if (Byte == '@' || Byte == '*')
				{
					++Index;
				}

				if (Byte == '\r')
				{
					++Index;
					continue;
				}
				if (Byte == '\n')
				{
					BreakLine();
					++Index;
					continue;
				}
				if (!Placed(Emit(-1, Byte)))
				{
					return Out;
				}
				++Index;
			}
		}
	}

	const FClassicIcon* FindClassicIcon(int32 Icon, const FClassicTextSettings& Settings)
	{
		if (Settings.Tables == nullptr || Icon < 0)
		{
			return nullptr;
		}
		if (FClassicTextTables::FirstOwn <= Icon)
		{
			const std::size_t Own = static_cast<std::size_t>(Icon - FClassicTextTables::FirstOwn);
			return Own < Settings.Tables->Own.size() ? &Settings.Tables->Own[Own] : nullptr;
		}
		const std::span<const FClassicIcon> Icons = Settings.Tables->Icons;
		std::size_t Entry = static_cast<std::size_t>(Icon);
		if (Icon == 100 || Icon == 101)
		{
			Entry = (Icon == 101) != Settings.bSwapConfirm ? 1 : 0;
		}
		else if (Icon >= 140)
		{
			const std::size_t Control = static_cast<std::size_t>(Icon - 140);
			Entry = Control < Settings.ControlIcons.size() ? Settings.ControlIcons[Control] : 0;
		}
		return Entry < Icons.size() ? &Icons[Entry] : nullptr;
	}

	int32 ClassicPopLength(std::span<const FClassicPopStep> Pop)
	{
		int32 Length = 0;
		for (const FClassicPopStep& Step : Pop)
		{
			Length += Step.Steps;
		}
		return Length;
	}

	std::optional<int32> CountClassicLetters(const std::string& Text, bool bCountLineBreaks)
	{
		int32 Count = 0;
		int32 Index = 0;
		bool bWrittenOut = false;
		for (uint8 Byte = ByteAt(Text, 0); Byte != 0; Byte = ByteAt(Text, Index))
		{
			if (Byte >= 0x80)
			{
				int32 Last = Index;
				TextDecoding::DecodeCharacter(Text, Last, ETextDecoding::Utf8, nullptr);
				++Count;
				Index = Last + 1;
				continue;
			}
			bWrittenOut = bWrittenOut || Byte == '@';
			if ((Byte == '@' || Byte == '*') && ByteAt(Text, Index + 1) != Byte)
			{
				uint8 Code = ByteAt(Text, Index + 1);
				int32 After = Index + 2;
				const bool bRestore = Code == '/';
				if (bRestore)
				{
					Code = ByteAt(Text, Index + 2);
					After = Index + 3;
				}
				if (!bWrittenOut)
				{
					const int32 Bytes = CountedBytes(Code, bRestore);
					if (Bytes < 0)
					{
						return EClassicTextResult::UnknownCode;
					}
					Index = After + Bytes;
					continue;
				}
				const ECounted Counted = CountedWrittenOut(Code);
				if (Counted == ECounted::Unknown)
				{
					return EClassicTextResult::UnknownCode;
				}
				Index = After;
				if (Counted == ECounted::WithArguments)
				{
					if (!bRestore && ByteAt(Text, After) == '(')
					{
						Index = PastClosing(Text, After);
						if (Index < 0)
						{
							return std::nullopt;
						}
					}
					Count += (IsLetterCode(Code) || Code == '#') ? 1 : 0;
				}
				continue;
			}
			if (Byte == '@' || Byte == '*')
			{
				++Index;
			}
			++Index;
			if (Byte != '\r')
			{
				Count += Byte == '\n' ? (bCountLineBreaks ? 1 : 0) : 1;
			}
		}
		return Count;
	}

	FClassicTextLayout LayOutClassicText(const std::string& Text, const FClassicTextStyle& Style,
		const FClassicTextSettings& Settings)
	{
		return FLayout(Text, Style, Settings).Run();
	}
}
