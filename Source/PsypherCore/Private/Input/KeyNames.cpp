#include "Input/KeyNames.h"

#include <algorithm>
#include <iterator>

namespace Psypher
{
	namespace
	{
		struct FKeyWords
		{
			std::string_view Name, Label;
		};

		/** Those that are not here are the window's (F11, Alt with Enter), the system's or the engine's own. */
		constexpr FKeyWords Known[] = {{"", ""},
			{"A", "A"}, {"B", "B"}, {"C", "C"}, {"D", "D"}, {"E", "E"}, {"F", "F"}, {"G", "G"}, {"H", "H"}, {"I", "I"}, {"J", "J"},
			{"K", "K"}, {"L", "L"}, {"M", "M"}, {"N", "N"}, {"O", "O"}, {"P", "P"}, {"Q", "Q"}, {"R", "R"}, {"S", "S"}, {"T", "T"},
			{"U", "U"}, {"V", "V"}, {"W", "W"}, {"X", "X"}, {"Y", "Y"}, {"Z", "Z"},
			{"Zero", "0"}, {"One", "1"}, {"Two", "2"}, {"Three", "3"}, {"Four", "4"}, {"Five", "5"}, {"Six", "6"}, {"Seven", "7"},
			{"Eight", "8"}, {"Nine", "9"},
			{"Up", "u"}, {"Down", "d"}, {"Left", "l"}, {"Right", "r"},
			{"SpaceBar", "SPACE"}, {"Enter", "ENTER"}, {"BackSpace", "BKSP"}, {"Escape", "ESC"}, {"Tab", "TAB"}, {"CapsLock", "CAPS"},
			{"LeftShift", "SHIFT"}, {"RightShift", "R SHIFT"}, {"LeftControl", "CTRL"}, {"RightControl", "R CTRL"},
			{"LeftAlt", "ALT"}, {"RightAlt", "R ALT"},
			{"Insert", "INS"}, {"Delete", "DEL"}, {"Home", "HOME"}, {"End", "END"}, {"PageUp", "PG UP"}, {"PageDown", "PG DN"},
			{"NumPadZero", "NUM 0"}, {"NumPadOne", "NUM 1"}, {"NumPadTwo", "NUM 2"}, {"NumPadThree", "NUM 3"}, {"NumPadFour", "NUM 4"},
			{"NumPadFive", "NUM 5"}, {"NumPadSix", "NUM 6"}, {"NumPadSeven", "NUM 7"}, {"NumPadEight", "NUM 8"}, {"NumPadNine", "NUM 9"},
			{"Multiply", "NUM *"}, {"Add", "NUM +"}, {"Subtract", "NUM -"}, {"Decimal", "NUM ."}, {"Divide", "NUM /"},
			{"Semicolon", ";"}, {"Equals", "="}, {"Comma", ","}, {"Hyphen", "-"}, {"Period", "."}, {"Slash", "/"},
			{"LeftBracket", "["}, {"Backslash", "\\"}, {"RightBracket", "]"}, {"Apostrophe", "'"},
			{"F1", "F1"}, {"F2", "F2"}, {"F3", "F3"}, {"F4", "F4"}, {"F5", "F5"}, {"F6", "F6"}, {"F7", "F7"}, {"F8", "F8"}, {"F9", "F9"},
			{"F10", "F10"},
			{"LeftMouseButton", "MOUSE L"}, {"RightMouseButton", "MOUSE R"}, {"MiddleMouseButton", "MOUSE M"},
			{"ThumbMouseButton", "MOUSE 4"}, {"ThumbMouseButton2", "MOUSE 5"}};

		const FKeyWords& WordsOf(FKeyNumber Key) { return Known[Key < std::size(Known) ? Key : NoKey]; }
	}

	FKeyNumber KeyNumbersEnd() { return static_cast<FKeyNumber>(std::size(Known)); }

	FKeyNumber KeyNamed(std::string_view Name)
	{
		const auto Found = std::ranges::find(Known, Name, &FKeyWords::Name);
		return Found == std::end(Known) ? NoKey : static_cast<FKeyNumber>(Found - std::begin(Known));
	}

	std::string_view KeyName(FKeyNumber Key) { return WordsOf(Key).Name; }

	std::string_view KeyLabel(FKeyNumber Key) { return WordsOf(Key).Label; }
}
