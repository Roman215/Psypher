#include "Simulation/Interface/TrophiesScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Text/PortLines.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** As many rows as the settings have. */
		constexpr int32 ListRows = 7;

		/** Its steps as it runs. */
		constexpr uint16 Choosing = 0, AsksToForget = 1;
	}

	FTrophiesScreen::FTrophiesScreen(int32 InTrophies) : FListScreen(ListRows, TrophyLine::Title), Trophies(InTrophies) {}

	void FTrophiesScreen::SetUp(const FScreenFrame&) { List(Trophies + 1); }

	int32 FTrophiesScreen::LineOf(int32 Place) const
	{
		return Place < Trophies ? TrophyLine::NameOf(Place) : static_cast<int32>(PortLine::ForgetTrophies);
	}

	int32 FTrophiesScreen::Help() const
	{
		return AtLast() ? static_cast<int32>(PortLine::ForgetTrophiesHelp) : TrophyLine::DetailOf(Choice());
	}

	FListValue FTrophiesScreen::Value(int32 Place) const
	{
		return Place < Trophies ? FListValue{.Shown = FListValue::EShown::Told, .Count = 1, .Line = TrophyLine::EarnedOf(Place)}
			: FListValue{};
	}

	void FTrophiesScreen::Change(FScreenFrame& Frame, int32 By)
	{
		Frame.PlaySound(MenuSound::Cursor);
		Select(std::clamp(Choice() + By * Rows(), 0, ItemCount() - 1));
	}

	void FTrophiesScreen::Take() { Sequence.SetStep(1, AsksToForget); }

	void FTrophiesScreen::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.Steps()[1] == Choosing)
		{
			(void)RunList(Frame);
			return;
		}
		FQuestionDialog& Question = Frame.Screens.Question;
		if (Sequence.OnEntry(1, true))
		{
			Question.Ask(PortLine::AsksToForget, true);
		}
		else if (Question.Closed())
		{
			if (Question.Answer() == FQuestionDialog::EAnswer::Yes && Frame.Screens.Places != nullptr)
			{
				Frame.Screens.Places->ForgetTrophies();
			}
			Sequence.SetStep(1, Choosing);
		}
	}
}
