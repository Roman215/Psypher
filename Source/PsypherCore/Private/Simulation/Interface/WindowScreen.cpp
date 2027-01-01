#include "Simulation/Interface/WindowScreen.h"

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

	FWindowScreen::FWindowScreen() : FListScreen(ListRows, PortLine::Window) {}

	void FWindowScreen::SetUp(const FScreenFrame& Frame)
	{
		Page.Read(Frame.Screens.Window, Frame.Objects.Settings.Options.Port, Frame.Objects.Settings.Languages);
		List(Page.Count());
	}

	// The last item's words are the game's own.
	int32 FWindowScreen::LineOf(int32 Place) const { return Page.IsLast(Place) ? DefaultsLine : Page.LineOf(Place); }

	int32 FWindowScreen::Help() const { return AtLast() ? DefaultsHelp : Page.HelpOf(Choice()); }

	void FWindowScreen::Change(FScreenFrame& Frame, int32 By)
	{
		if (!Page.Value(Choice()).HasOn(By))
		{
			return;
		}
		Frame.PlaySound(MenuSound::Cursor);
		Page.Change(Choice(), By);
	}

	void FWindowScreen::WhileRunning(FScreenFrame& Frame)
	{
		Page.Follow();
		if (RunList(Frame))
		{
			Page.Hand(Frame.Objects.Settings.Options.Port);
		}
	}
}
