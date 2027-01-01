#include "Presentation/Classic/ClassicTrophyRows.h"

#include "Text/PortLines.h"

#include <utility>

namespace Psypher::Presentation
{
	FClassicTrophyRows::FClassicTrophyRows(const std::vector<std::string>& Lines, std::function<void()> InForgets) : Forgets(std::move(InForgets))
	{
		Named = GivenLine::Of(Lines.front());
		for (std::size_t At = 1; At + TrophyLine::EachHas <= Lines.size(); At += TrophyLine::EachHas)
		{
			Rows.push_back({GivenLine::Of(Lines[At]), GivenLine::Of(Lines[At + 1] + "\n" + Lines[At + 2])});
		}
		Rows.push_back({PortLine::ForgetTrophies, PortLine::ForgetClassicTrophiesHelp});
	}
}
