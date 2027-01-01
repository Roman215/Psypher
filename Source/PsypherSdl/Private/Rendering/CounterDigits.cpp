#include "Rendering/CounterDigits.h"

#include <algorithm>
#include <array>
#include <string>

namespace Psypher::Sdl
{
	namespace
	{
		constexpr int32 DigitWidth = 3, DigitHeight = 5;

		/** Each digit's rows from the top, three squares each, the left one's bit the highest. */
		constexpr std::array<std::array<uint8, DigitHeight>, 10> Digits = {{
			{7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7}, {5, 5, 7, 1, 1},
			{7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 1, 1, 1}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7},
		}};
	}

	FCounterDigits CounterDigits(int32 Number, int32 Width, int32 Height)
	{
		FCounterDigits Made;
		if (Number < 0)
		{
			return Made;
		}
		const std::string Written = std::to_string(Number);
		const int32 Square = std::max(2, Height / 270), Next = (DigitWidth + 1) * Square, Margin = 4 * Square;
		int32 Left = Width - Margin - static_cast<int32>(Written.size()) * Next + Square;
		for (const char Digit : Written)
		{
			for (int32 Row = 0; Row < DigitHeight; ++Row)
			{
				for (int32 Column = 0; Column < DigitWidth; ++Column)
				{
					if ((Digits[static_cast<std::size_t>(Digit - '0')][static_cast<std::size_t>(Row)] & 4 >> Column) != 0)
					{
						const int32 X = Left + Column * Square, Y = Margin + Row * Square, Off = std::max(1, Square / 2);
						Made.Lit.push_back({X, Y, X + Square, Y + Square});
						Made.Shadow.push_back({X + Off, Y + Off, X + Off + Square, Y + Off + Square});
					}
				}
			}
			Left += Next;
		}
		return Made;
	}
}
