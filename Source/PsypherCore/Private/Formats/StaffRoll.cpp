#include "Formats/StaffRoll.h"

namespace Psypher
{
	namespace
	{
		constexpr std::size_t SkippedMark = 3;
		constexpr std::size_t LongestLine = 254;
	}

	TResult<std::vector<std::string>> ReadStaffRollLines(std::span<const uint8> Bytes)
	{
		std::vector<std::string> Lines;
		std::string Line;
		bool bFormatted = false;
		const auto Finish = [&Lines, &Line, &bFormatted]
		{
			if (!Line.empty())
			{
				bFormatted = bFormatted || Line.find('%') != std::string::npos;
				Lines.push_back(Line.substr(0, LongestLine));
				Line.clear();
			}
		};
		for (std::size_t At = SkippedMark; At < Bytes.size(); ++At)
		{
			const char Letter = static_cast<char>(Bytes[At]);
			if (Letter == '\0' || Letter == '\n')
			{
				Finish();
			}
			else if (Letter == '\r')
			{
				if (Line.empty())
				{
					Line = " ";
				}
				Finish();
			}
			else
			{
				Line.push_back(Letter);
			}
		}
		Finish();

		if (bFormatted)
		{
			return MakeError("staff roll: a line holds a printf conversion");
		}
		return Lines;
	}
}
