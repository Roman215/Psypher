#include "Simulation/Interface/UpdatesScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/PortLines.h"

namespace Psypher
{
	namespace
	{
		constexpr int32 ListRows = 7;
	}

	FUpdatesScreen::FUpdatesScreen() : FListScreen(ListRows, PortLine::Updates) {}

	void FUpdatesScreen::SetUp(const FScreenFrame& Frame)
	{
		Page.Read(*Frame.Screens.Updates, Frame.Objects.Settings.Options.Port);
		List(Page.Count());
	}

	// The last item's words are the game's own.
	int32 FUpdatesScreen::LineOf(int32 Place) const { return Page.IsLast(Place) ? DefaultsLine : Page.LineOf(Place); }

	int32 FUpdatesScreen::Help() const { return AtLast() ? DefaultsHelp : Page.HelpOf(Choice()); }

	void FUpdatesScreen::Change(FScreenFrame& Frame, int32 By)
	{
		if (!Page.Value(Choice()).HasOn(By))
		{
			return;
		}
		Frame.PlaySound(MenuSound::Cursor);
		Page.Change(Choice(), By);
	}

	void FUpdatesScreen::WhileRunning(FScreenFrame& Frame)
	{
		if (RunList(Frame))
		{
			Page.Hand(Frame.Objects.Settings.Options.Port);
		}
	}
}
