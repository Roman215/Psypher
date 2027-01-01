#include "Input/ButtonStyle.h"

#include <algorithm>
#include <initializer_list>
#include <string>

namespace Psypher
{
	EButtonStyle StyleOfPad(std::string_view Name)
	{
		std::string Lower(Name);
		std::ranges::transform(Lower, Lower.begin(),
			[](char Letter) { return 'A' <= Letter && Letter <= 'Z' ? static_cast<char>(Letter - 'A' + 'a') : Letter; });
		const auto Has = [&Lower](std::initializer_list<std::string_view> Words)
		{
			return std::ranges::any_of(Words, [&Lower](std::string_view Word) { return Lower.find(Word) != std::string::npos; });
		};
		if (Has({"dualsense", "dualshock", "playstation", "ps3", "ps4", "ps5"}))
		{
			return EButtonStyle::PlayStation;
		}
		return Has({"nintendo", "switch", "joy-con", "pro controller"}) ? EButtonStyle::Nintendo : EButtonStyle::Xbox;
	}
}
