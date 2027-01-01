#include "Foundation/PathText.h"

#include "Foundation/Types.h"

#include <type_traits>

namespace Psypher
{
	std::string PathText(const std::filesystem::path& Path)
	{
		const auto& Native = Path.native();
		if constexpr (std::is_same_v<std::filesystem::path::value_type, char>)
		{
			return std::string(Native.begin(), Native.end());
		}
		else
		{
			std::string Text;
			for (std::size_t At = 0; At < Native.size(); ++At)
			{
				constexpr uint32 Unreadable = 0xFFFD;
				uint32 Code = static_cast<uint32>(Native[At]) & 0xFFFF;
				if (Code == '\\')
				{
					Code = '/';
				}
				else if (0xD800 <= Code && Code < 0xE000)
				{
					const uint32 Second = At + 1 < Native.size() ? static_cast<uint32>(Native[At + 1]) & 0xFFFF : 0;
					const bool bPair = Code < 0xDC00 && 0xDC00 <= Second && Second < 0xE000;
					Code = bPair ? 0x10000 + ((Code - 0xD800) << 10) + (Second - 0xDC00) : Unreadable;
					At += bPair ? 1 : 0;
				}
				if (Code < 0x80)
				{
					Text += static_cast<char>(Code);
					continue;
				}
				const int32 Following = Code < 0x800 ? 1 : Code < 0x10000 ? 2 : 3;
				constexpr uint32 Leads[] = {0, 0xC0, 0xE0, 0xF0};
				Text += static_cast<char>(Leads[Following] | (Code >> (6 * Following)));
				for (int32 Left = Following - 1; 0 <= Left; --Left)
				{
					Text += static_cast<char>(0x80 | ((Code >> (6 * Left)) & 0x3F));
				}
			}
			return Text;
		}
	}

	std::filesystem::path TextPath(std::string_view Text)
	{
		// The type whose texts the library reads as UTF-8 on every system.
		return std::filesystem::path(std::u8string(Text.begin(), Text.end()));
	}

	std::string NameText(const std::filesystem::path& Path)
	{
		return PathText(Path.filename());
	}
}
