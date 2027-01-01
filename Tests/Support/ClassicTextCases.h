#pragma once

#include "Foundation/Types.h"
#include "Support/TextCases.h"
#include "Support/XorShift32.h"
#include "Text/ClassicText.h"
#include "Text/GlyphTable.h"

#include <array>
#include <string>

namespace Psypher::Tests
{
	/**
	 * A Classic lettering test's case: a font of its own, the language's width, whether the confirm buttons are
	 * swapped, a text record's style and a string, drawn from the case's numbers in the order the oracle's script draws
	 * them, so both sides build the same case.
	 */
	struct FClassicTextCase
	{
		FGlyphTable Font;
		float WidthFactor = 0.9f;
		bool bSwapConfirm = false;
		FClassicTextStyle Style;
		std::string Text;
	};

	namespace ClassicTextCaseDetail
	{
		constexpr uint32 Seed = 0x434C5458u;
		constexpr uint32 MissingPage = 0x31;
		/** The characters a case's letters are drawn from, those of the pages its font has. */
		constexpr std::array<uint32, 9> Characters = {0xE9, 0x2014, 0x201D, 0xEA, 0x300C, 0xFF21, 0x4E00, 0x0152, 0x0041};

		inline std::string Utf8(uint32 Character)
		{
			if (Character < 0x80)
			{
				return std::string(1, static_cast<char>(Character));
			}
			return TextCaseDetail::Utf8(Character);
		}

		inline std::string Number(int32 Value)
		{
			return std::to_string(Value);
		}

		inline std::string Arguments(std::initializer_list<int32> Values)
		{
			std::string Out = "(";
			bool bFirst = true;
			for (const int32 Value : Values)
			{
				Out += (bFirst ? "" : ",") + Number(Value);
				bFirst = false;
			}
			return Out + ")";
		}

		inline int32 Below(FXorShift32& Random, uint32 Limit)
		{
			return static_cast<int32>(Random.Below(Limit));
		}

		inline int32 Icon(FXorShift32& Random)
		{
			const uint32 Kind = Random.Below(4);
			if (Kind == 0)
			{
				return Random.Below(2) == 0 ? 100 : 101;
			}
			if (Kind == 1)
			{
				return 140 + Below(Random, 11);
			}
			return Below(Random, 45);
		}

		inline std::string Written(FXorShift32& Random)
		{
			const uint32 Kind = Random.Below(22);
			if (Kind == 0) return "@#" + Arguments({Icon(Random)});
			if (Kind == 1) return "@$" + Arguments({Below(Random, 5)});
			if (Kind <= 4)
			{
				std::string Code = std::string("@") + "CFbi"[Random.Below(4)];
				if (Random.Below(4) == 0)
				{
					Code += "(" + Number(Below(Random, 9)) + ")";
				}
				return Code;
			}
			if (Kind == 5) return "@M" + Arguments({Below(Random, 9) - 1});
			if (Kind <= 8) return std::string("@") + "XYZ"[Kind - 6] + Arguments({TextCaseDetail::Signed(Random, 41)});
			if (Kind == 9)
			{
				const int32 Step = Below(Random, 5);
				return "@a" + Arguments({Step, Below(Random, 25)});
			}
			if (Kind == 10)
			{
				const int32 Red = Below(Random, 300);
				const int32 Green = Below(Random, 300);
				return "@c" + Arguments({Red, Green, Below(Random, 300)});
			}
			if (Kind == 11) return "@c" + Arguments({Below(Random, 13) - 1});
			if (Kind == 12)
			{
				const int32 Red = Below(Random, 300);
				return "@c" + Arguments({Red, Below(Random, 300)});
			}
			if (Kind == 13) return "@f" + Arguments({Below(Random, 31)});
			if (Kind == 14) return "@s" + Arguments({Below(Random, 13) - 1});
			if (Kind == 15) return "@t" + Arguments({Below(Random, 7)});
			if (Kind == 16) return "@w" + Arguments({Below(Random, 21)});
			if (Kind <= 18) return std::string("@") + "xy"[Kind - 17] + Arguments({TextCaseDetail::Signed(Random, 17)});
			if (Kind == 19) return "@e" + Arguments({100 + Icon(Random)});
			if (Kind == 20) return std::string("@/") + "CFMXYZabcfistwxy$"[Random.Below(17)];
			return std::string("@") + "MscX"[Random.Below(4)];
		}

		inline char Byte(FXorShift32& Random)
		{
			const uint32 Value = 1 + Random.Below(255);
			return static_cast<char>(Value == 0x2A || Value == 0x40 || Value == 0x5C ? 0x41 : Value);
		}

		inline std::string AsBytes(FXorShift32& Random)
		{
			const uint32 Kind = Random.Below(8);
			std::string Out = "*";
			if (Kind == 0)
			{
				Out += "XYxy"[Random.Below(4)];
				Out += Byte(Random);
			}
			else if (Kind == 1)
			{
				Out += 's';
				Out += static_cast<char>(1 + Random.Below(44));
			}
			else if (Kind == 2)
			{
				Out += "tw"[Random.Below(2)];
				Out += static_cast<char>(1 + Random.Below(20));
			}
			else if (Kind == 3)
			{
				Out += 'c';
				for (int32 Channel = 0; Channel < 3; ++Channel)
				{
					Out += Byte(Random);
				}
			}
			else if (Kind == 4)
			{
				Out += 'f';
				Out += static_cast<char>(1 + Random.Below(30));
				Out += static_cast<char>(1 + Random.Below(2));
			}
			else if (Kind == 5)
			{
				Out += "bFi"[Random.Below(3)];
			}
			else if (Kind == 6)
			{
				Out += '/';
				Out += "cfstxyFbi"[Random.Below(9)];
			}
			else
			{
				Out += '*';
			}
			return Out;
		}

		inline std::string Piece(FXorShift32& Random, const std::vector<uint32>& Letters)
		{
			const uint32 Kind = Random.Below(26);
			if (Kind <= 8)
			{
				const uint32 Value = 0x21 + Random.Below(94);
				return std::string(1, static_cast<char>(Value == 0x40 || Value == 0x2A || Value == 0x5C ? 0x41 : Value));
			}
			if (Kind == 9) return " ";
			if (Kind == 10) return "\n";
			if (Kind == 11) return "\r";
			if (Kind == 12) return "\\n";
			if (Kind == 13) return Utf8(Letters[Random.Below(static_cast<uint32>(Letters.size()))]);
			if (Kind == 14) return Random.Below(2) == 0 ? "@@" : "\\x";
			if (Kind <= 18) return AsBytes(Random);
			return Written(Random);
		}

		inline std::string Fault(FXorShift32& Random)
		{
			const uint32 Kind = Random.Below(4);
			if (Kind == 0) return "@e" + Arguments({Below(Random, 16)});
			if (Kind == 1) return Utf8(MissingPage << 8 | Random.Below(256));
			if (Kind == 2) return "@e" + Arguments({16 + Below(Random, 84)});
			return "@q";
		}
	}

	inline FClassicTextCase MakeClassicTextCase(uint32 Index)
	{
		using namespace ClassicTextCaseDetail;
		FXorShift32 Random(Seed + Index);
		FClassicTextCase Case;
		Case.Font = TextCaseDetail::MakeTable(Random);
		Case.WidthFactor = std::array<float, 4>{0.9f, 0.8f, 1.0f, 0.75f}[Random.Below(4)];
		Case.bSwapConfirm = Random.Below(2) == 1;
		Case.Style.Spacing = static_cast<float>(TextCaseDetail::Signed(Random, 9));
		Case.Style.LineGap = static_cast<float>(TextCaseDetail::Signed(Random, 13));
		Case.Style.Step = Below(Random, 5);
		Case.Style.Fade = static_cast<int16>(Random.Below(25));
		Case.Style.Flags = std::array<uint8, 4>{0, 0x04, 0x08, 0x10}[Random.Below(4)];
		Case.Style.Size = std::array<uint8, 6>{5, 8, 11, 13, 22, 33}[Random.Below(6)];
		Case.Style.Scale = std::array<float, 4>{1.0f, 0.5f, 1.5f, 0.75f}[Random.Below(4)];
		Case.Style.bCentred = Random.Below(3) == 0;
		std::vector<uint32> Letters;
		for (const uint32 Character : Characters)
		{
			if (Case.Font.Find(static_cast<uint16>(Character)) != nullptr)
			{
				Letters.push_back(Character);
			}
		}
		std::vector<std::string> Pieces;
		for (uint32 Count = Random.Below(40), Piece = 0; Piece < Count; ++Piece)
		{
			Pieces.push_back(ClassicTextCaseDetail::Piece(Random, Letters));
		}
		if (Random.Below(8) == 0)
		{
			const uint32 At = Random.Below(static_cast<uint32>(Pieces.size()) + 1);
			Pieces.insert(Pieces.begin() + At, Fault(Random));
		}
		if (Random.Below(16) == 0)
		{
			Pieces.push_back("@w(");
		}
		for (const std::string& Piece : Pieces)
		{
			Case.Text += Piece;
		}
		return Case;
	}

	/** How many layout cases there are, which the drawing cases choose among. */
	inline constexpr uint32 ClassicLayoutCases = 40;

	/** A frame of a drawing case: the text drawn, a copy of it, or its fade-out started. */
	enum class EClassicFrame : uint8
	{
		Text,
		Copy,
		FadeOut,
	};

	/** A Classic drawing test's case: one of the layout cases, a box, a placement and the frames drawn. */
	struct FClassicDrawCase
	{
		uint32 Layout = 0;
		bool bBoxed = true;
		FClassicTextBox Box;
		FClassicTextPlacement Placement;
		FClassicTextDrawing Drawing;
		/** Each frame's kind, and a copy's steps into the fade-out or the steps the fade-out starts with. */
		std::vector<std::pair<EClassicFrame, uint32>> Frames;
	};

	inline FClassicDrawCase MakeClassicDrawCase(uint32 Index)
	{
		using ClassicTextCaseDetail::Below;
		FXorShift32 Random(0x434C5444u + Index);
		FClassicDrawCase Case;
		Case.Layout = Random.Below(ClassicLayoutCases);
		Case.bBoxed = Random.Below(5) != 0;
		Case.Box.Clock = Below(Random, 10);
		Case.Box.Flags = Random.Below(4) == 0 ? EClassicTextBoxFlags::Held : 0;
		Case.Box.Layer = std::array<int16, 4>{0x3D, 0x2B, 0x30, 0x3A}[Random.Below(4)];
		Case.Box.FadeSteps = static_cast<uint16>(10 + Random.Below(60));
		for (uint8& Channel : Case.Box.Colour)
		{
			Channel = static_cast<uint8>(Random.Below(256));
		}
		Case.Placement.OffsetX = static_cast<float>(TextCaseDetail::Signed(Random, 40));
		Case.Placement.OffsetY = static_cast<float>(TextCaseDetail::Signed(Random, 40));
		Case.Placement.MaxWidth = std::array<float, 3>{100000.0f, 40.0f, 200.0f}[Random.Below(3)];
		Case.Placement.bShownWhole = Random.Below(6) == 0;
		Case.Drawing.X = static_cast<float>(TextCaseDetail::Signed(Random, 200));
		Case.Drawing.Y = static_cast<float>(TextCaseDetail::Signed(Random, 200));
		Case.Drawing.Step = Below(Random, 4);
		Case.Drawing.Layer = Case.Box.Layer;
		for (uint32 Count = 4 + Random.Below(28), Frame = 0; Frame < Count; ++Frame)
		{
			const uint32 Kind = Random.Below(10);
			if (Kind == 0)
			{
				Case.Frames.emplace_back(EClassicFrame::Copy, 1 + Random.Below(2));
			}
			else if (Kind == 1)
			{
				Case.Frames.emplace_back(EClassicFrame::FadeOut, Random.Below(Case.Box.FadeSteps + 1u));
			}
			else
			{
				Case.Frames.emplace_back(EClassicFrame::Text, 0);
			}
		}
		return Case;
	}
}
