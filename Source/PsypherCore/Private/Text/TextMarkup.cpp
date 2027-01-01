#include "Text/TextMarkup.h"

#include "Simulation/Math/SingleFloat.h"
#include "Text/TextDecoding.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace Psypher::TextMarkup
{
	namespace
	{
		constexpr int32 MaxArguments = 16;

		struct FArguments
		{
			int32 Count = 0;
			std::array<uint32, MaxArguments> Integers = {};
			std::array<float, MaxArguments> Floats = {};
		};

		/** An integer argument as the C library's strtoul reads it in base 10, kept to its low 32 bits. */
		uint32 ParseInteger(const std::string& Token)
		{
			std::size_t At = 0;
			bool bNegative = false;
			if (At < Token.size() && (Token[At] == '+' || Token[At] == '-'))
			{
				bNegative = Token[At] == '-';
				++At;
			}
			uint64 Value = 0;
			bool bDigits = false;
			for (; At < Token.size() && Token[At] >= '0' && Token[At] <= '9'; ++At)
			{
				const uint64 Digit = static_cast<uint64>(Token[At] - '0');
				if (Value > (std::numeric_limits<uint64>::max() - Digit) / 10)
				{
					return std::numeric_limits<uint32>::max();
				}
				Value = Value * 10 + Digit;
				bDigits = true;
			}
			if (!bDigits)
			{
				return 0;
			}
			return static_cast<uint32>(bNegative ? 0 - Value : Value);
		}

		/** A float argument as the C library's strtod reads it, rounded to single precision. (std::from_chars is not there for
		 * floats on every system.) */
		float ParseFloat(const std::string& Token)
		{
			return static_cast<float>(std::strtod(Token.c_str(), nullptr));
		}

		bool IsNumberByte(uint8 Byte)
		{
			return (Byte >= '0' && Byte <= '9') || Byte == '-' || Byte == '.' || Byte == '+';
		}

		/**
		 * The arguments in parentheses at Position, if there are any: numbers separated by commas, of which only digits,
		 * signs and points are kept, sixteen at most. Position is left on the closing parenthesis (or the text's end,
		 * which the game's own strings never reach unclosed).
		 */
		FArguments ReadArguments(const std::string& Text, int32& Position, bool bFloats)
		{
			FArguments Arguments;
			if (TextDecoding::ByteAt(Text, Position) != '(')
			{
				return Arguments;
			}
			std::string Token;
			const auto Store = [&]
			{
				if (Arguments.Count < MaxArguments && !Token.empty())
				{
					if (bFloats)
					{
						Arguments.Floats[static_cast<std::size_t>(Arguments.Count)] = ParseFloat(Token);
					}
					else
					{
						Arguments.Integers[static_cast<std::size_t>(Arguments.Count)] = ParseInteger(Token);
					}
					++Arguments.Count;
					Token.clear();
				}
			};
			for (++Position; static_cast<std::size_t>(Position) < Text.size(); ++Position)
			{
				const uint8 Byte = TextDecoding::ByteAt(Text, Position);
				if (Byte == ')')
				{
					break;
				}
				if (IsNumberByte(Byte))
				{
					Token.push_back(static_cast<char>(Byte));
				}
				else if (Byte == ',')
				{
					Store();
				}
			}
			Store();
			return Arguments;
		}

		FArguments ReadArgumentsAfterLetter(const std::string& Text, int32& Position, bool bFloats)
		{
			++Position;
			return ReadArguments(Text, Position, bFloats);
		}

		void RestoreFlag(FTextStyle& Style, const FTextStyle& Default, uint8 Flag)
		{
			Style.Flags = static_cast<uint8>((Style.Flags & ~Flag) | (Default.Flags & Flag));
		}

		void ReadClosingCode(const std::string& Text, int32& Position, FTextStyle& Style, const FTextStyle& Default, float& LineScale)
		{
			++Position;
			switch (TextDecoding::ByteAt(Text, Position))
			{
			case 'F': RestoreFlag(Style, Default, ETextStyleFlags::SameStart); break;
			case 'X': Style.PenX = Default.PenX; break;
			case 'Y': Style.PenY = Default.PenY; break;
			case 'Z': RestoreFlag(Style, Default, ETextStyleFlags::FullWidth); break;
			case 'a': Style.Flags &= static_cast<uint8>(~ETextStyleFlags::Marked); break;
			case 'b': RestoreFlag(Style, Default, ETextStyleFlags::Bold); break;
			case 'c': Style.Colour = Default.Colour; break;
			case 'f': Style.Fade = Default.Fade; break;
			case 'i': RestoreFlag(Style, Default, ETextStyleFlags::Italic); break;
			case 'j': Style.Flags |= ETextStyleFlags::Marked; break;
			case 's':
				if (LineScale < Style.ScaleY)
				{
					LineScale = Style.ScaleY;
				}
				Style.ScaleX = Default.ScaleX;
				Style.ScaleY = Default.ScaleY;
				break;
			case 't': Style.Step = Default.Step; break;
			case 'v': RestoreFlag(Style, Default, ETextStyleFlags::Pop); break;
			case 'x': Style.Spacing = Default.Spacing; break;
			case 'y': Style.LineGap = Default.LineGap; break;
			default: break;
			}
		}

		void ReadColour(const std::string& Text, int32& Position, FTextStyle& Style, std::span<const std::array<uint8, 4>> Palette)
		{
			const FArguments Arguments = ReadArgumentsAfterLetter(Text, Position, false);
			if (Arguments.Count == 3)
			{
				for (std::size_t Channel = 0; Channel < 3; ++Channel)
				{
					Style.Colour[Channel] = static_cast<uint8>(Arguments.Integers[Channel]);
				}
			}
			else if (Arguments.Count == 1 && Arguments.Integers[0] < Palette.size())
			{
				const std::array<uint8, 4>& Entry = Palette[Arguments.Integers[0]];
				std::copy_n(Entry.begin(), 3, Style.Colour.begin());
			}
		}

		void ReadScale(const std::string& Text, int32& Position, FTextStyle& Style, float& LineScale)
		{
			const FArguments Arguments = ReadArgumentsAfterLetter(Text, Position, true);
			if (Arguments.Count == 1)
			{
				Style.ScaleX = Arguments.Floats[0];
				Style.ScaleY = Arguments.Floats[0];
			}
			else if (Arguments.Count == 2)
			{
				Style.ScaleX = Arguments.Floats[0];
				Style.ScaleY = Arguments.Floats[1];
			}
			if (LineScale < Style.ScaleY)
			{
				LineScale = Style.ScaleY;
			}
		}
	}

	FCode ReadCode(const std::string& Text, int32& Position, FTextStyle& Style, const FTextStyle& Default, float& LineScale,
		std::span<const std::array<uint8, 4>> Palette, std::span<const FTextIcon> Icons)
	{
		FCode Code;
		FArguments Arguments;
		switch (TextDecoding::ByteAt(Text, Position))
		{
		case '#':
			Arguments = ReadArgumentsAfterLetter(Text, Position, false);
			if (Arguments.Count == 1)
			{
				Code.Icon = static_cast<int32>(Arguments.Integers[0]);
				Style.IconScale = Arguments.Integers[0] < Icons.size() ? Icons[Arguments.Integers[0]].Scale : 1.0f;
			}
			break;
		case '@': Code.bLiteralAt = true; break;
		case 'F': Style.Flags |= ETextStyleFlags::SameStart; break;
		case 'X':
			Arguments = ReadArgumentsAfterLetter(Text, Position, false);
			if (Arguments.Count == 1)
			{
				Style.PenX = static_cast<float>(static_cast<int32>(Arguments.Integers[0])) + Style.PenX;
			}
			break;
		case 'Y':
			Arguments = ReadArgumentsAfterLetter(Text, Position, false);
			if (Arguments.Count == 1)
			{
				Style.PenY = static_cast<float>(static_cast<int32>(Arguments.Integers[0])) + Style.PenY;
			}
			break;
		case 'Z': Style.Flags |= ETextStyleFlags::FullWidth; break;
		case 'a': Style.Flags |= ETextStyleFlags::Marked; break;
		case 'b':
			Style.Flags |= ETextStyleFlags::Bold;
			Style.BoldStrokes = 1;
			if (TextDecoding::ByteAt(Text, static_cast<int64>(Position) + 1) == '(')
			{
				Arguments = ReadArgumentsAfterLetter(Text, Position, false);
				if (Arguments.Count == 1)
				{
					Style.BoldStrokes = static_cast<uint8>(Arguments.Integers[0]);
				}
			}
			break;
		case 'c': ReadColour(Text, Position, Style, Palette); break;
		case 'f':
			Arguments = ReadArgumentsAfterLetter(Text, Position, false);
			if (Arguments.Count == 1)
			{
				Style.Fade = static_cast<uint16>(Arguments.Integers[0]);
			}
			break;
		case 'i':
			Style.Flags |= ETextStyleFlags::Italic;
			Style.Slant = 0xAAA;
			if (TextDecoding::ByteAt(Text, static_cast<int64>(Position) + 1) == '(')
			{
				Arguments = ReadArgumentsAfterLetter(Text, Position, true);
				if (Arguments.Count == 1)
				{
					Style.Slant = static_cast<uint16>(Simulation::TruncateToInt32(Arguments.Floats[0] * 182.04445f));
				}
			}
			break;
		case 'j': Style.Flags &= static_cast<uint8>(~ETextStyleFlags::Marked); break;
		case 's': ReadScale(Text, Position, Style, LineScale); break;
		case 't':
			Arguments = ReadArgumentsAfterLetter(Text, Position, false);
			if (Arguments.Count == 1)
			{
				Style.Step = static_cast<uint16>(Arguments.Integers[0]);
			}
			break;
		case 'v': Style.Flags |= ETextStyleFlags::Pop; break;
		case 'w':
			Arguments = ReadArgumentsAfterLetter(Text, Position, false);
			if (Arguments.Count == 1)
			{
				Style.Start = static_cast<uint16>(Style.Start + Arguments.Integers[0]);
			}
			break;
		case 'x':
			Arguments = ReadArgumentsAfterLetter(Text, Position, false);
			if (Arguments.Count == 1)
			{
				Style.Spacing = static_cast<float>(static_cast<int32>(Arguments.Integers[0]));
			}
			break;
		case 'y':
			Arguments = ReadArgumentsAfterLetter(Text, Position, false);
			if (Arguments.Count == 1)
			{
				Style.LineGap = static_cast<float>(static_cast<int32>(Arguments.Integers[0]));
			}
			break;
		case '/': ReadClosingCode(Text, Position, Style, Default, LineScale); break;
		default: break;
		}
		return Code;
	}
}
