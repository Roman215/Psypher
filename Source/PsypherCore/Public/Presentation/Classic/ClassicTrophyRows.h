#pragma once

#include "Simulation/Interface/PortRows.h"

#include <functional>
#include <string>
#include <vector>

namespace Psypher::Presentation
{
	/** The Classic mode's trophies as a page of the port's options: the name of each, and under it what it is for and when it was
	 * earned. The last row lets go of all that are. */
	class FClassicTrophyRows final : public IPortRows
	{
	public:
		/** `Lines`: what the list of them says, its title first, then three to a trophy. */
		PSYPHERCORE_API FClassicTrophyRows(const std::vector<std::string>& Lines, std::function<void()> InForgets);

		int32 Title() const override { return Named; }
		int32 Count() const override { return static_cast<int32>(Rows.size()); }
		int32 LineOf(int32 Place) const override { return Rows[static_cast<std::size_t>(Place)].Name; }
		int32 HelpOf(int32 Place) const override { return Rows[static_cast<std::size_t>(Place)].Help; }
		FListValue Value(int32) const override { return {}; }
		void Change(int32, int32) override {}
		void SetBack() override { Forgets(); }
		void Hand(FPortOptions&) const override {}

	private:
		struct FRow
		{
			int32 Name, Help;
		};
		int32 Named = 0;
		std::vector<FRow> Rows;
		std::function<void()> Forgets;
	};
}
