#include "Simulation/Interface/UpdateList.h"

#include "Simulation/Interface/GameUpdates.h"
#include "Simulation/PortOptions.h"
#include "Text/PortLines.h"

namespace Psypher
{
	int32 FUpdateList::NameOf(const IGameUpdates& Updates)
	{
		return Updates.News().State == EUpdateState::Newer ? PortLine::UpdateAvailable : PortLine::Updates;
	}

	void FUpdateList::Read(IGameUpdates& InUpdates, const FPortOptions& Options)
	{
		Updates = &InUpdates;
		bAtStart = Options.bAsksForUpdates;
	}

	int32 FUpdateList::Title() const { return PortLine::Updates; }

	int32 FUpdateList::LineOf(int32 Place) const
	{
		return Place == Newest ? PortLine::NewestVersion : Place == AtStart ? PortLine::AsksAtStart : PortLine::Defaults;
	}

	int32 FUpdateList::HelpOf(int32 Place) const
	{
		if (Place == Newest) { return Updates->News().State == EUpdateState::Newer ? PortLine::OpensPageHelp : PortLine::AsksNowHelp; }
		return Place == AtStart ? PortLine::AsksAtStartHelp : PortLine::DefaultsHelp;
	}

	FListValue FUpdateList::Value(int32 Place) const
	{
		using EShown = FListValue::EShown;
		if (Place == AtStart)
		{
			return {.Shown = EShown::Words, .Value = bAtStart ? 1 : 0, .Count = 2, .Line = bAtStart ? PortLine::On : PortLine::Off};
		}
		if (Place != Newest) { return {}; }
		const FUpdateNews& News = Updates->News();
		return {.Shown = EShown::Told, .Line = News.State == EUpdateState::Newer ? GivenLine::Of(News.Version)
			: PortLine::FirstUpdateState + static_cast<int32>(News.State)};
	}

	void FUpdateList::Change(int32 Place, int32 Side)
	{
		if (Value(Place).HasOn(Side)) { bAtStart = 0 < Side; }
	}

	void FUpdateList::SetBack() { bAtStart = FPortOptions().bAsksForUpdates; }

	void FUpdateList::Hand(FPortOptions& Into) const { Into.bAsksForUpdates = bAtStart; }

	void FUpdateList::Take(int32 Place)
	{
		if (Place != Newest) { SetBack(); }
		else if (Updates->News().State == EUpdateState::Newer) { Updates->OpenPage(); }
		else { Updates->Ask(); }
	}
}
