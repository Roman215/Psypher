#include "Simulation/Interface/ListScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Player/LogicalInputs.h"

#include <algorithm>

namespace Psypher
{
	void FListScreen::List(int32 InCount)
	{
		Count = InCount;
		Filled = std::min(Rows(), Count);
		WindowTop = 0;
		Select(0);
	}

	void FListScreen::Relist(int32 InCount, int32 Place)
	{
		Count = InCount;
		Fill(std::min(Rows(), Count));
		Select(Place);
	}

	bool FListScreen::RunList(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Frame.Inputs.Suppress(ELogicalInput::Pause);
		}
		if (Frame.Repeated(ELogicalInput::MenuUp))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Select(Choice() - 1);
		}
		else if (Frame.Repeated(ELogicalInput::MenuDown))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Select(Choice() + 1);
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			if (GoesBack())
			{
				return true;
			}
			Sequence.SetStep(0, ScreenStep::Closing);
			return false;
		}
		else if (Frame.Pressed(ELogicalInput::MenuConfirm) && MayTake())
		{
			Frame.PlaySound(MenuSound::Decided);
			Take();
		}
		if (Frame.Repeated(ELogicalInput::MenuLeft))
		{
			Change(Frame, -1);
		}
		else if (Frame.Repeated(ELogicalInput::MenuRight))
		{
			Change(Frame, 1);
		}
		return true;
	}

	void FListScreen::Select(int32 Place)
	{
		// The rows the list keeps between the one chosen and its edge.
		constexpr int32 Margin = 1;
		Chosen = (Place + Count) % Count;
		WindowTop = std::clamp(WindowTop, Chosen + Margin - (Rows() - 1), Chosen - Margin);
		WindowTop = std::clamp(WindowTop, 0, std::max(0, Count - Rows()));
		Cursor = Chosen - WindowTop;
		for (int32 Row = 0; Row < Rows(); ++Row)
		{
			Write(Row, Row < Filled ? LineOf(WindowTop + Row) : -1);
		}
	}
}
